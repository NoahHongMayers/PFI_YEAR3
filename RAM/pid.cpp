
#include "pid.h"
#include <algorithm>

PID::PID(double kp, double ki, double kd,
         double minOutput, double maxOutput)
    : kp_(kp),
      ki_(ki),
      kd_(kd),
      integral_(0.0),
      previousError_(0.0),
      firstCalculation_(true),
      minOutput_(minOutput),
      maxOutput_(maxOutput)
{
}

double PID::calculate(double setpoint, double measurement, double dt)
{
    if (dt <= 0.0)
        return 0.0;

    // Calculate error
    double error = setpoint - measurement;

    // Proportional term
    double p = kp_ * error;

    // Derivative on error
    double d = 0.0;
    if (!firstCalculation_)
        d = kd_ * (error - previousError_) / dt;

    // Candidate integral term
    double newIntegral = integral_ + error * dt;
    double i = ki_ * newIntegral;

    double output = p + i + d;

    // Conditional integration anti-windup
    if (!((output > maxOutput_ && error * ki_ > 0.0) || (output < minOutput_ && error * ki_ < 0.0)))
    {
        integral_ = newIntegral;
    }

    // Final PID output
    output = p + ki_ * integral_ + d;

    output = std::clamp(output, minOutput_, maxOutput_);

    // Save current error
    previousError_ = error;
    firstCalculation_ = false;

    return output;
}

void PID::setTunings(double kp, double ki, double kd)
{
    kp_ = kp;
    ki_ = ki;
    kd_ = kd;
}

void PID::setOutputLimits(double minOutput, double maxOutput)
{
    if (minOutput >= maxOutput)
        return;

    minOutput_ = minOutput;
    maxOutput_ = maxOutput;
}

void PID::reset()
{
    integral_ = 0.0;
    previousError_ = 0.0;
    firstCalculation_ = true;
}
