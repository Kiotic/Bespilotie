#include "altitudefilter.h"
#include <QtGlobal>

AltitudeFilter::AltitudeFilter(double alpha)
    : m_alpha(qBound(0.01, alpha, 1.0))
{
}

double AltitudeFilter::update(double measurement)
{
    m_estimate = m_alpha * measurement + (1.0 - m_alpha) * m_estimate;
    return m_estimate;
}

void AltitudeFilter::reset(double value)
{
    m_estimate = value;
}

void AltitudeFilter::setAlpha(double alpha)
{
    m_alpha = qBound(0.01, alpha, 1.0);
}

double AltitudeFilter::alpha() const
{
    return m_alpha;
}
