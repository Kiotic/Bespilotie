#ifndef COMPLEMENTARYFILTER_H
#define COMPLEMENTARYFILTER_H

class ComplementaryFilter
{
public:
    explicit ComplementaryFilter(double alpha = 0.95);

    double update(double gyroRate, double accelAngle, double dt);
    void reset(double value);

private:
    double m_alpha;
    double m_angle = 0.0;
};

#endif
