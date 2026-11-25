#ifndef PID_H
#define PID_H

class PID
{
public:
    PID(double kp, double ki, double kd,
        double minOutput = 0.0, double maxOutput = 100.0);

    // Calculate PID output
    double calculate(double setpoint, double measurement, double dt);

    // Change PID gains
    void setTunings(double kp, double ki, double kd);

    // Change output limits
    void setOutputLimits(double minOutput, double maxOutput);

    // Clear previous PID calculations
    void reset();

private:
    double kp_;
    double ki_;
    double kd_;

    double integral_;
    double previousMeasurement_;
    bool firstCalculation_;

    double minOutput_;
    double maxOutput_;
};

#endif
