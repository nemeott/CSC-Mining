/**
 * @file lifod-channel.cc
 * @author Wyatt Cliff
 * @brief Implementations for the LiFOD visible-light channel model.
 */

#include "lifod-channel.h"

#include <algorithm>
#include <cmath>

namespace lifod
{

const double kPi = 3.14159265358979323846;

double
LambertianOrder(double semiAngleDeg)
{
    return -std::log(2.0) / std::log(std::cos(semiAngleDeg * kPi / 180.0));
}

double
ChannelGain(const VlcLinkParams& params, double distanceM)
{
    // Outside the receiver field of view or at zero distance, this model has no valid gain.
    if (params.rxAngleDeg > params.fovDeg || distanceM <= 0)
    {
        return 0.0;
    }
    const double order = LambertianOrder(params.ledSemiAngleDeg);
    const double irradianceAngle = params.txAngleDeg * kPi / 180.0;
    const double incidenceAngle = params.rxAngleDeg * kPi / 180.0;
    return (order + 1.0) * params.pdAreaM2 / (2.0 * kPi * distanceM * distanceM) *
           std::pow(std::cos(irradianceAngle), order) * params.filterGain * params.lensGain *
           std::cos(incidenceAngle);
}

double
QFunc(double value)
{
    return 0.5 * std::erfc(value / std::sqrt(2.0));
}

double
OokQArg(const VlcLinkParams& params, double distanceM)
{
    return params.responsivityAW * params.peakOpticalPowerW * ChannelGain(params, distanceM) /
           (2.0 * params.noiseStdA);
}

double
OokBer(const VlcLinkParams& params, double distanceM)
{
    return QFunc(OokQArg(params, distanceM));
}

double
SnrDb(const VlcLinkParams& params, double distanceM)
{
    const double qArgument = OokQArg(params, distanceM);
    return qArgument > 1e-5 ? 20.0 * std::log10(qArgument) : -100.0;
}

double
DataSymbolFraction(double dimming)
{
    // Placeholder model: reduce data slots with distance from 50% dimming, but retain a floor.
    return std::max(0.05, 1.0 - std::fabs(2.0 * dimming - 1.0));
}

} // namespace lifod