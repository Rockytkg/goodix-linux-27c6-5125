// SIGFM algorithm for libfprint

// Copyright (C) 2022 Matthieu CHARETTE <matthieu.charette@gmail.com>
// Copyright (c) 2022 Natasha England-Elbro <ashenglandelbro@protonmail.com>
// Copyright (c) 2022 Timur Mangliev <tigrmango@gmail.com>

// This library is free software; you can redistribute it and/or
// modify it under the terms of the GNU Lesser General Public
// License as published by the Free Software Foundation; either
// version 2.1 of the License, or (at your option) any later version.

// This library is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
// Lesser General Public License for more details.

// You should have received a copy of the GNU Lesser General Public
// License along with this library; if not, write to the Free Software
// Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA
//

#include "sigfm.h"
#include "binary.hpp"
#include "img-info.hpp"

#include "geometry.hpp"
#include <opencv2/features2d.hpp>
#include <memory>
#include <cmath>
#include <tuple>
#include <vector>

namespace bin {

template<>
struct serializer<SigfmImgInfo> : public std::true_type {
    static void serialize(const SigfmImgInfo& info, stream& out)
    {
        out << info.keypoints << info.descriptors;
    }
};

template<>
struct deserializer<SigfmImgInfo> : public std::true_type {
    static SigfmImgInfo deserialize(stream& in)
    {
        SigfmImgInfo info;
        in >> info.keypoints >> info.descriptors;
        return info;
    }
};
} // namespace bin

namespace {
constexpr auto distance_match = 0.75;
constexpr auto length_match = 0.05;

constexpr std::size_t min_match = 5;
// Correspondences whose keypoints sit at (almost) the same sensor pixel come
// from the sensor's fixed pattern, not from the finger: they are dropped.
constexpr auto min_displacement = 2.0;
struct match {
    cv::Point2i p1;
    cv::Point2i p2;
    match(cv::Point2i ip1, cv::Point2i ip2) : p1{ip1}, p2{ip2} {}
    match() : p1{cv::Point2i(0, 0)}, p2{cv::Point2i(0, 0)} {}
    bool operator==(const match& right) const
    {
        return std::tie(this->p1, this->p2) == std::tie(right.p1, right.p2);
    }
    bool operator<(const match& right) const
    {
        return std::tie(p1.y, p1.x, p2.y, p2.x) <
               std::tie(right.p1.y, right.p1.x, right.p2.y, right.p2.x);
    }
};
} // namespace

SigfmImgInfo* sigfm_copy_info(SigfmImgInfo* info) { return new SigfmImgInfo{*info}; }

int sigfm_keypoints_count(SigfmImgInfo* info) { return info->keypoints.size(); }
unsigned char* sigfm_serialize_binary(SigfmImgInfo* info, int* outlen)
{
    bin::stream s;
    s << *info;
    *outlen = s.size();
    return s.copy_buffer();
}

SigfmImgInfo* sigfm_deserialize_binary(const unsigned char* bytes, int len)
{
    try {
        if (!bytes || len <= 0) return nullptr;
        bin::stream s{bytes, bytes + len};
        auto info = std::make_unique<SigfmImgInfo>();
        s >> *info;
        return info.release();
    }
    catch (const std::exception&) {
        return nullptr;
    }
}

SigfmImgInfo* sigfm_extract(const SigfmPix* pix, int width, int height)
{
    if (!pix || width <= 0 || height <= 0 || width > INT_MAX / height)
        return nullptr;
    try {
        // SIFT reads the borrowed pixels synchronously.
        cv::Mat img(height, width, CV_8UC1, const_cast<SigfmPix*>(pix));
        auto info = std::make_unique<SigfmImgInfo>();
        cv::SIFT::create()->detectAndCompute(img, cv::noArray(),
                                             info->keypoints, info->descriptors);
        return info.release();
    } catch (...) {
        return nullptr;
    }
}

int sigfm_match_score(SigfmImgInfo* frame, SigfmImgInfo* enrolled)
{
    try {
        if (!frame || !enrolled) return -1;
        if (frame->keypoints.size() < min_match || enrolled->keypoints.size() < 2) return 0;
        std::vector<match> matches;
        // Release KNN results before allocating pairwise geometry.
        {
            std::vector<std::vector<cv::DMatch>> points;
            cv::BFMatcher bfm;
            bfm.knnMatch(frame->descriptors, enrolled->descriptors, points, 2);
            matches.reserve(points.size());
            for (const auto& pts : points) {
                if (pts.size() < 2) {
                    continue;
                }
                const cv::DMatch& match_1 = pts.at(0);
                if (match_1.distance < distance_match * pts.at(1).distance) {
                    const cv::Point2f& kp1 = frame->keypoints.at(match_1.queryIdx).pt;
                    const cv::Point2f& kp2 = enrolled->keypoints.at(match_1.trainIdx).pt;
                    if (cv::norm(kp1 - kp2) <= min_displacement)
                        continue;
                    matches.emplace_back(kp1, kp2);
                }
            }
        }
        std::sort(matches.begin(), matches.end());
        matches.erase(std::unique(matches.begin(), matches.end()), matches.end());
        if (matches.size() < min_match) return 0;

        std::vector<sigfm::Angle> angles;
        for (std::size_t j = 0; j < matches.size(); j++) {
            const auto& match_1 = matches[j];
            for (std::size_t k = j + 1; k < matches.size(); k++) {
                const auto& match_2 = matches[k];

                const cv::Point2d u = cv::Point2d(match_1.p1) - cv::Point2d(match_2.p1);
                const cv::Point2d v = cv::Point2d(match_1.p2) - cv::Point2d(match_2.p2);
                const double a = cv::norm(u), b = cv::norm(v);
                if (a == 0 || b == 0 || 1 - std::min(a,b) / std::max(a,b) > length_match)
                    continue;
                const double product = a * b;
                angles.push_back({
                    std::acos(std::clamp(u.cross(v) / product, -1.0, 1.0)),
                    CV_PI / 2 + std::asin(std::clamp(u.dot(v) / product, -1.0, 1.0))
                });
            }
        }
        return angles.size() < min_match ? 0 : sigfm::score(angles);
    }
    catch (...) {
        return -1;
    }
}

void sigfm_free_info(SigfmImgInfo* info) { delete info; }
