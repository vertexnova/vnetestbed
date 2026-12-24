#pragma once
/* ---------------------------------------------------------------------
 * Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
 * Licensed under the Apache License, Version 2.0 (the "License")
 *
 * Author:    Ajeet Singh Yadav
 * Created:   December 2026
 *
 * Autodoc:   yes
 * ----------------------------------------------------------------------
 */

/**
 * @file window/double_click_detector.h
 * @brief Recognises double clicks from button presses, for window libraries that do not report them.
 */

#include <cmath>

namespace vne {
namespace testbed {
namespace window {

/**
 * @class DoubleClickDetector
 * @brief Two presses of the same button, close in time and position, make a double click.
 */
class DoubleClickDetector {
   public:
    /** Longest time between the two presses, in seconds. */
    static constexpr double kMaxIntervalSeconds = 0.4;
    /** Largest cursor movement between the two presses, per axis, in pixels. */
    static constexpr double kMaxDistancePixels = 5.0;

    /**
     * @brief Records a button press.
     * @return True if this press completes a double click. The next press then starts a new one.
     */
    [[nodiscard]] bool press(int button, double x, double y, double time_seconds) noexcept {
        const bool is_double = armed_ && button == button_ && time_seconds - time_ <= kMaxIntervalSeconds
                               && std::fabs(x - x_) <= kMaxDistancePixels && std::fabs(y - y_) <= kMaxDistancePixels;
        armed_ = !is_double;
        button_ = button;
        x_ = x;
        y_ = y;
        time_ = time_seconds;
        return is_double;
    }

   private:
    bool armed_{false};
    int button_{0};
    double x_{0.0};
    double y_{0.0};
    double time_{0.0};
};

}  // namespace window
}  // namespace testbed
}  // namespace vne
