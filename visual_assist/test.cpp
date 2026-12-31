// Synthetic check: a panning textured scene with one independently moving square.
#include "detect.h"
#include <cstdio>
int main() {
    cv::Mat world(600, 1000, CV_8U);
    cv::RNG rng(1);
    rng.fill(world, cv::RNG::UNIFORM, 0, 255);
    cv::GaussianBlur(world, world, cv::Size(7, 7), 0);
    cv::normalize(world, world, 0, 255, cv::NORM_MINMAX);
    for (int mode = 0; mode < 2; ++mode) {
        Detector d; int hit = 0, stray = 0;
        for (int i = 0; i < 30; ++i) {
            cv::Mat f = world(cv::Rect(mode ? i * 4 : 0, 50, 768, 432)).clone();
            const cv::Rect obj(100 + i * 7, 130, 40, 60);
            world(cv::Rect(500, 400, 40, 60)).copyTo(f(obj));
            for (const auto& [r, sc] : d.run(f, Options())) ((r & obj).area() > 0 ? hit : stray)++;
        }
        std::printf("%s camera: object outlined in %d/30 frames, %d stray boxes\n", mode ? "moving" : "still", hit, stray);
    }
    // Depth: near pillars slide faster than the background when the camera turns.
    Detector d; int falseBoxes = 0, kept = 0;
    for (int i = 0; i < 40; ++i) {
        const int turn = i < 15 ? 0 : i - 14;
        cv::Mat f = world(cv::Rect(turn * 3, 50, 768, 432)).clone();
        for (int k = 0; k < 4; ++k)
            world(cv::Rect(60 * k, 0, 40, 200)).copyTo(f(cv::Rect(250 + k * 140 - turn * 7 % 200, 200, 40, 200)));
        const cv::Rect obj(100 + i * 5 - turn * 3, 90, 50, 70);
        world(cv::Rect(500, 400, 50, 70)).copyTo(f(obj));
        for (const auto& [r, sc] : d.run(f, Options()))
            if ((r & obj).area() > 0) kept += i >= 15; else falseBoxes += i >= 15;
    }
    std::printf("turning with depth: %d false boxes, object still outlined in %d/25 frames\n", falseBoxes, kept);
    // Memory: seen while still, hidden while the camera pans, then back.
    Detector m; int again = 0, first = -1;
    for (int i = 0; i < 100; ++i) {
        const int pan = i < 20 ? 0 : std::min(i - 19, 70) * 3;
        cv::Mat f = world(cv::Rect(pan, 50, 768, 432)).clone();
        const cv::Rect obj(400 + (i < 20 ? i * 4 : 76 + (i % 4) * 4) - pan, 150, 40, 70);
        const bool there = i < 20 || i >= 60;
        if (there) world(cv::Rect(500, 400, 40, 70)).copyTo(f(obj));
        for (const auto& [r, sc] : m.run(f, Options()))
            if (i >= 60 && i < 90 && (r & obj).area() > 0) { ++again; if (first < 0) first = i - 60; }
    }
    std::printf("reappearing while panning: outlined in %d/30 frames, first after %d\n", again, first);
    // Size cap: something far bigger than a player.
    Detector big; int tall = 0, wide = 0;
    for (int i = 0; i < 20; ++i) {
        cv::Mat f = world(cv::Rect(0, 50, 768, 432)).clone();
        world(cv::Rect(600, 100, 200, 320)).copyTo(f(cv::Rect(50 + i * 12, 60, 200, 320)));
        for (const auto& [r, sc] : big.run(f, Options())) { tall = std::max(tall, r.height); wide += r.width > r.height; }
    }
    std::printf("oversized mover: tallest box %d (limit 194), %d wider than tall\n", tall, wide);
}
