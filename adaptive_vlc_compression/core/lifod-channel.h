/**
 * @file lifod-channel.h
 * @author Wyatt Cliff
 * 
 * Defines the LiFOD visible-light channel model.
 */

#ifndef LIFOD_CHANNEL_H
#define LIFOD_CHANNEL_H

/**
 * @namespace lifod
 * Core types and algorithms for the LiFOD modulation scheme.
 */
namespace lifod
{

/// @brief The mathematical constant pi.
extern const double kPi;

/**
 * @struct VlcLinkParams
 * Parameters used by the visible-light channel model.
 */
struct VlcLinkParams
{
    public:
        /// @brief LED half-power semi-angle in degrees.
        double ledSemiAngleDeg = 60.0;

        /// @brief Photodiode area in square metres.
        double pdAreaM2 = 1e-4;

        /// @brief Receiver field of view in degrees.
        double fovDeg = 70.0;

        /// @brief Optical filter gain.
        double filterGain = 1.0;

        /// @brief Optical lens gain.
        double lensGain = 1.0;

        /// @brief Photodetector responsivity in amperes per watt.
        double responsivityAW = 0.4;

        /// @brief Peak optical power for an OOK one symbol, in watts.
        double peakOpticalPowerW = 1.0;

        /// @brief Receiver noise standard deviation in amperes.
        double noiseStdA = 3e-7;

        /// @brief Transmitter irradiance angle in degrees.
        double txAngleDeg = 0.0;

        /// @brief Receiver incidence angle in degrees.
        double rxAngleDeg = 0.0;
};

/// @brief Calculate the Lambertian emission order from the LED semi-angle.
double LambertianOrder(double semiAngleDeg);

/// @brief Calculate the DC channel gain H(0) at a distance in metres.
double ChannelGain(const VlcLinkParams& params, double distanceM);

/// @brief Evaluate the tail probability of the standard normal distribution.
double QFunc(double value);

/// @brief Calculate the Q-function argument for OOK detection.
double OokQArg(const VlcLinkParams& params, double distanceM);

/// @brief Estimate the OOK bit error rate at a given distance.
double OokBer(const VlcLinkParams& params, double distanceM);

/// @brief Calculate the length controller's SNR estimate in decibels.
double SnrDb(const VlcLinkParams& params, double distanceM);

/// @brief Estimate the fraction of symbol slots available for data after dimming.
double DataSymbolFraction(double dimming);

} // namespace lifod

#endif
