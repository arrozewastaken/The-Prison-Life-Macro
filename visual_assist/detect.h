// Moving-object detection: flow -> camera homography -> difference -> grouping -> player likelihood.
#pragma once
#include <opencv2/imgproc.hpp>
#include <opencv2/calib3d.hpp>
#include <opencv2/video/tracking.hpp>
#include <algorithm>
#include <cmath>
#include <vector>

struct Options {
    int sensitivity = 50, minSize = 15, persist = 1; // %, area at 40% detail / 10, frames
    int top = 8, bottom = 12, sides = 0;             // HUD mask, % of the view
    bool ignoreSelf = false;                         // skip your own third-person character
    int turnLimit = 8;                               // tenths of a px (at 40%) of camera movement
    int detail = 30;                                 // processing resolution, % of the game window
    int group = 12;                                  // join boxes this close (px at 40%)
    int confidence = 80;                             // least likelihood to outline, %
    bool findMoving = true;                          // add new players while the camera moves
};
struct Found { cv::Rect box; int score; };

class Detector {
    struct Track { cv::Rect box; int score, hits, misses; bool shown, moved, known = false; };
    // A player outlined while the camera was still: where it is now, its size and its look.
    struct Memory { cv::Point2f at; cv::Size size; cv::Mat look; int age; };
    std::vector<Memory> memory;
    static constexpr int memoryFrames = 700, memorySlots = 32; // about 20 s
    cv::Mat prev, prevSkip;
    std::vector<Track> tracks;
    int age = 0; // frames since the points were last refreshed
    std::vector<cv::Point2f> a, b, off; // matched points, and their motion the camera can't explain
    std::vector<cv::Point2f> keep;      // points carried to the next frame
    static float median(std::vector<float>& v) {
        if (v.empty()) return 0;
        std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end());
        return v[v.size() / 2];
    }
    // Typical motion of the points inside r (but outside 'hole').
    cv::Point2f typical(const std::vector<cv::Point2f>& v, cv::Rect r, cv::Rect hole, int& n) const {
        std::vector<float> x, y;
        for (size_t i = 0; i < a.size(); ++i)
            if (r.contains(cv::Point(a[i])) && !hole.contains(cv::Point(a[i]))) { x.push_back(v[i].x); y.push_back(v[i].y); }
        n = static_cast<int>(x.size());
        return {median(x), median(y)};
    }
    static cv::Rect grow(cv::Rect r, int by) { return {r.x - by, r.y - by, r.width + 2 * by, r.height + 2 * by}; }
    // No outline is bigger than a close-up Roblox player: 45% of the view tall, and never wider than tall.
    static cv::Rect fit(cv::Rect r, cv::Size view) {
        const int h = std::min(r.height, view.height * 45 / 100), w = std::min(r.width, h);
        return {r.x + (r.width - w) / 2, r.y + (r.height - h) / 2, w, h};
    }
    static cv::Mat lookOf(const cv::Mat& gray, cv::Rect r) {
        r &= cv::Rect(0, 0, gray.cols, gray.rows);
        cv::Mat look;
        if (r.width >= 3 && r.height >= 3) cv::resize(gray(r), look, cv::Size(12, 24), 0, 0, cv::INTER_AREA);
        return look;
    }
    // How suspicious a box first seen while moving is: 0 = just like a remembered player, 100 = like none.
    // 'known' is set when the look, size and place all agree with one of them.
    int suspicion(const cv::Mat& gray, cv::Rect r, bool& known) const {
        known = false;
        const cv::Mat look = lookOf(gray, r);
        const cv::Point2f at(r.x + r.width / 2.0f, r.y + r.height / 2.0f);
        float best = 100;
        for (const auto& m : memory) {
            float same = 0;
            if (!look.empty()) {
                cv::Mat match;
                cv::matchTemplate(look, m.look, match, cv::TM_CCOEFF_NORMED);
                same = std::max(match.at<float>(0), 0.0f);
            }
            const float size = static_cast<float>(std::min(r.height, m.size.height)) / std::max(r.height, m.size.height);
            const float close = std::max(0.0f, 1 - static_cast<float>(cv::norm(at - m.at)) / (3 * m.size.height));
            const float sus = 100 - 40 * same - 30 * size - 30 * close;
            best = std::min(best, sus);
            known |= sus <= 35 && same >= 0.6f && size >= 0.6f && close > 0;
        }
        return cvRound(best);
    }
    void remember(const cv::Mat& gray, cv::Rect r) {
        const cv::Mat look = lookOf(gray, r);
        if (look.empty()) return;
        const cv::Point2f at(r.x + r.width / 2.0f, r.y + r.height / 2.0f);
        const Memory now{at, r.size(), look, 0};
        for (auto& m : memory)
            if (cv::norm(at - m.at) < r.width) { m = now; return; }
        if (memory.size() >= memorySlots)
            memory.erase(std::max_element(memory.begin(), memory.end(), [](const Memory& x, const Memory& y) { return x.age < y.age; }));
        memory.push_back(now);
    }
public:
    cv::Point2f viewShift{}; bool hasShift = false;
    // Nothing is checked for a while: drop the live outlines, keep the remembered players.
    void pause() { prev.release(); tracks.clear(); keep.clear(); for (auto& m : memory) ++m.age; }
    // 'skip' marks pixels to ignore (our own outlines, if the capture includes them).
    std::vector<Found> run(const cv::Mat& gray, const Options& o, const cv::Mat& skip = cv::Mat()) {
        hasShift = false;
        const float k = o.detail / 40.0f;
        const cv::Mat own = skip.empty() ? cv::Mat::zeros(gray.size(), CV_8U) : skip;
        std::vector<Found> found;
        for (auto& m : memory) ++m.age;
        memory.erase(std::remove_if(memory.begin(), memory.end(), [](const Memory& m) { return m.age > memoryFrames; }), memory.end());
        bool moving = false;
        a.clear(); b.clear(); off.clear();
        if (prev.size() == gray.size()) found = find(gray, own, o, k, moving);
        else { tracks.clear(); if (!prev.empty()) memory.clear(); }
        gray.copyTo(prev);
        own.copyTo(prevSkip);

        // Carry outlines along with their points, then match the new detections to them.
        for (auto& t : tracks) {
            int n; const cv::Point2f p0 = typical(a, t.box, {}, n), p1 = typical(b, t.box, {}, n);
            if (n >= 2) { t.box.x += cvRound(p1.x - p0.x); t.box.y += cvRound(p1.y - p0.y); }
            ++t.misses;
        }
        for (const auto& f : found) {
            auto it = std::find_if(tracks.begin(), tracks.end(), [&](const Track& t) {
                return t.misses > 0 && (t.box & f.box).area() > t.box.area() * 3 / 10; });
            if (it == tracks.end()) { Track t{f.box, f.score, 1, 0, false, moving};
                if (moving) suspicion(gray, fit(f.box, gray.size()), t.known);
                tracks.push_back(t); continue; }
            it->box = f.box; ++it->hits; it->misses = 0;
            // A player already outlined keeps its score; weak evidence while moving can't lower it.
            if (!it->shown) it->score = (it->score + f.score + 1) / 2;
            else if (!moving) it->score = std::max(it->score, f.score);
        }
        tracks.erase(std::remove_if(tracks.begin(), tracks.end(), [&](const Track& t) {
            return t.misses > (t.hits < std::max(o.persist, 2) ? 0 : moving ? 30 : 8); }), tracks.end());

        std::vector<Found> out;
        for (auto& t : tracks) {
            // Seen again = likelier, but only trusted for things first found with a still camera.
            const int score = std::min(100, t.score + (t.moved ? 0 : std::min(t.hits - 1, 2) * 10));
            const int need = t.moved ? std::max(o.persist, t.known ? 2 : 4) : o.persist; // moving finds must repeat
            if (t.shown || (t.hits >= need && score >= o.confidence)) { t.shown = true;
                const cv::Rect box = fit(t.box, gray.size());
                out.push_back({box, score});
                if (!moving && !t.moved && !t.misses) remember(gray, box);
            }
        }
        return out;
    }
private:
    void probe(const cv::Mat& gray, cv::Rect r, std::vector<cv::Point2f>& from, std::vector<cv::Point2f>& to) const {
        std::vector<cv::Point2f> p, q;
        for (int y = 1; y <= 3; ++y)
            for (int x = 1; x <= 2; ++x) p.emplace_back(r.x + r.width * x / 3.0f, r.y + r.height * y / 4.0f);
        std::vector<uchar> status; std::vector<float> err;
        cv::calcOpticalFlowPyrLK(prev, gray, p, q, status, err, cv::Size(11, 11), 2);
        for (size_t i = 0; i < p.size(); ++i)
            if (status[i]) { from.push_back(p[i]); to.push_back(q[i]); }
    }
    std::vector<Found> find(const cv::Mat& gray, const cv::Mat& own, const Options& o, float k, bool& moving) {
        const int W = gray.cols, H = gray.rows;
        cv::Mat mask = cv::Mat::zeros(gray.size(), CV_8U);
        const int x = W * o.sides / 100, y = H * o.top / 100;
        mask(cv::Rect(x, y, W - 2 * x, H - y - H * o.bottom / 100)).setTo(255);
        mask.setTo(0, prevSkip);

        std::vector<cv::Point2f> p0, p1, proj;
        for (const auto& p : keep)
            if (p.x >= 0 && p.y >= 0 && p.x < W - 1 && p.y < H - 1 && mask.at<uchar>(cv::Point(p))) p0.push_back(p);
        keep.clear();
        if (p0.size() < 130 || ++age >= 8) { cv::goodFeaturesToTrack(prev, p0, 220, 0.01, 6, mask); age = 0; }
        if (p0.size() < 8) return {};
        std::vector<uchar> status;
        std::vector<float> err, shift;
        cv::calcOpticalFlowPyrLK(prev, gray, p0, p1, status, err, cv::Size(15, 15), 2);
        for (size_t i = 0; i < p0.size(); ++i)
            if (status[i]) {
                a.push_back(p0[i]); b.push_back(p1[i]);
                shift.push_back(static_cast<float>(cv::norm(p1[i] - p0[i])));
                keep.push_back(p1[i]);
            }
        if (a.size() < 8) return {};
        moving = median(shift) > o.turnLimit / 10.0f * k;
        const cv::Mat M = cv::findHomography(a, b, cv::RANSAC, 2.0);
        if (M.empty()) return {};
        {   // how far the view moved at the middle of the picture, for frame warping
            const std::vector<cv::Point2f> mid{{gray.cols / 2.0f, gray.rows / 2.0f}};
            std::vector<cv::Point2f> to;
            cv::perspectiveTransform(mid, to, M);
            viewShift = to[0] - mid[0]; hasShift = true;
        }
        // Remembered players stay at the same spot in the world as the view moves.
        if (moving && !memory.empty()) {
            std::vector<cv::Point2f> from, to;
            for (const auto& m : memory) from.push_back(m.at);
            cv::perspectiveTransform(from, to, M);
            for (size_t i = 0; i < memory.size(); ++i) memory[i].at = to[i];
        }
        cv::perspectiveTransform(a, proj, M);
        for (size_t i = 0; i < a.size(); ++i) off.push_back(b[i] - proj[i]);

        cv::Mat warped, valid, diff;
        cv::warpPerspective(prev, warped, M, gray.size());
        cv::warpPerspective(mask, valid, M, gray.size(), cv::INTER_NEAREST);
        cv::erode(valid, valid, cv::Mat(), cv::Point(-1, -1), 3);
        valid &= mask;
        cv::absdiff(gray, warped, diff);
        diff.setTo(0, valid == 0);
        diff.setTo(0, own);
        cv::GaussianBlur(diff, diff, cv::Size(3, 3), 0);
        cv::threshold(diff, diff, 65 - o.sensitivity * 55 / 100 + (moving ? 8 : 0), 255, cv::THRESH_BINARY);
        cv::dilate(diff, diff, cv::Mat(), cv::Point(-1, -1), 2);
        if (cv::countNonZero(diff) > W * H * 35 / 100) return {}; // cut or very fast turn

        // Group nearby fragments (arms, legs, head) into one box.
        std::vector<std::vector<cv::Point>> contours;
        cv::findContours(diff, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);
        std::vector<cv::Rect> boxes;
        for (const auto& c : contours)
            if (cv::contourArea(c) >= 8) boxes.push_back(cv::boundingRect(c));
        const int gap = cvRound(o.group * k / 2);
        for (bool merged = true; merged;) {
            merged = false;
            for (size_t i = 0; i < boxes.size(); ++i)
                for (size_t j = i + 1; j < boxes.size(); ++j)
                    if ((grow(boxes[i], gap) & grow(boxes[j], gap)).area() > 0) {
                        boxes[i] |= boxes[j]; boxes.erase(boxes.begin() + j--); merged = true;
                    }
        }

        // Static scenery, near or far, stays on its epipolar line. A flat view or pure turn has no depth to test.
        cv::Mat F;
        int fits = 0;
        for (const auto& v : off) fits += cv::norm(v) < 1.0;
        const bool depth = moving && fits < static_cast<int>(off.size()) * 97 / 100;
        if (depth) F = cv::findFundamentalMat(a, b, cv::FM_RANSAC, 0.7, 0.99);
        struct Cand { cv::Rect r; cv::Point2f own; float proof; };
        std::vector<Cand> cands;
        for (const auto& r : boxes) {
            const int cx = r.x + r.width / 2, cy = r.y + r.height / 2;
            if (cv::countNonZero(diff(r)) < o.minSize * 10 * k * k) continue;
            if (o.ignoreSelf && cx > W * 40 / 100 && cx < W * 60 / 100 && cy > H * 45 / 100 && cy < H * 80 / 100) continue;
            if (moving && !o.findMoving) { cands.push_back({r, {}, 0}); continue; }
            std::vector<cv::Point2f> p, q;
            for (size_t i = 0; i < a.size(); ++i)
                if (r.contains(cv::Point(a[i]))) { p.push_back(a[i]); q.push_back(b[i]); }
            // Distant players hold too few tracked points: sample a few inside the box.
            if (moving && p.size() < 4) probe(gray, r, p, q);
            int around;
            const cv::Point2f ring = typical(off, grow(r, std::max(r.width, 20)), r, around);
            cv::Point2f own;
            float proof = 0;
            if (!p.empty()) {
                std::vector<cv::Point2f> proj;
                std::vector<float> dx, dy;
                std::vector<cv::Vec3f> lines;
                cv::perspectiveTransform(p, proj, M);
                if (F.rows == 3) cv::computeCorrespondEpilines(p, 1, F, lines);
                for (size_t i = 0; i < p.size(); ++i) {
                    const cv::Point2f v = q[i] - proj[i];
                    dx.push_back(v.x); dy.push_back(v.y);
                    const bool odd = depth
                        ? !lines.empty() && std::abs(lines[i][0] * q[i].x + lines[i][1] * q[i].y + lines[i][2]) > 0.8f
                        : cv::norm(v - (around ? ring : cv::Point2f())) > 1.0;
                    proof += odd;
                }
                proof /= p.size();
                own = {median(dx), median(dy)};
                if (around) own -= ring;
            }
            cands.push_back({r, own, proof});
        }

        std::vector<Found> out;
        for (const auto& c : cands) {
            const float tall = static_cast<float>(c.r.height) / c.r.width;
            const float area = static_cast<float>(c.r.area()) / (W * H);
            int score = tall >= 1 && tall <= 3.5f ? 25 : tall >= 0.6f && tall < 1 ? 10 : 0; // player-shaped
            if (area > 0.0004f && area < 0.12f) score += 15;                                // player-sized
            if (!moving) score += 40; // a still camera makes any change trustworthy
            else {
                // Outlier: most of its points break the pattern the camera's movement explains.
                score += c.proof >= 0.3f ? cvRound(50 * c.proof) : -20;
                // Terrain: many boxes sliding the same way is a camera pattern.
                for (const auto& other : cands)
                    if (&other != &c && cv::norm(other.own) > 0.5f && cv::norm(other.own - c.own) < 1.0f) score -= 10;
            }
            if (moving && !memory.empty()) {
                bool known;
                const int sus = suspicion(gray, fit(c.r, gray.size()), known);
                if (known) score = std::max(score, o.confidence);
                else score -= std::max(sus - 50, 0) / 2;
            }
            out.push_back({c.r, std::max(std::min(score, moving ? 90 : 100), 0)});
        }
        return out;
    }
};
