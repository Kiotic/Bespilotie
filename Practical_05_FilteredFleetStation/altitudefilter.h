#ifndef ALTITUDEFILTER_H
#define ALTITUDEFILTER_H

class AltitudeFilter
{
public:
    explicit AltitudeFilter(double alpha = 0.2);

    double update(double measurement);
    void reset(double value);
    void setAlpha(double alpha);
    double alpha() const;

private:
    double m_alpha;
    double m_estimate = 0.0;
};

#endif
