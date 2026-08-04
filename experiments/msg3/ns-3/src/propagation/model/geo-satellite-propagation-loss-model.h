/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
#ifndef GEO_SATELLITE_PROPAGATION_LOSS_MODEL_H
#define GEO_SATELLITE_PROPAGATION_LOSS_MODEL_H

#include "ns3/propagation-loss-model.h"
#include "ns3/random-variable-stream.h"

namespace ns3 {

/**
 * GEO satellite propagation loss model for NB-IoT NTN uplink.
 *
 * L_total = FSPL(d,f) + L_atm + L_rain + X_shadow
 *
 * - FSPL: free-space path loss (Friis)
 * - L_atm: fixed atmospheric gaseous attenuation (ITU-R P.676)
 * - L_rain: log-normal rain attenuation (ITU-R P.618)
 * - X_shadow: zero-mean Gaussian shadow fading
 */
class GeoSatellitePropagationLossModel : public PropagationLossModel
{
public:
  static TypeId GetTypeId (void);
  GeoSatellitePropagationLossModel ();

  // PropagationLossModel interface
  virtual double DoCalcRxPower (double txPowerDbm,
                                Ptr<MobilityModel> a,
                                Ptr<MobilityModel> b) const override;
  virtual int64_t DoAssignStreams (int64_t stream) override;

private:
  double m_frequency;        // Hz
  double m_atmLoss;          // dB, fixed atmospheric loss
  double m_rainMean;         // dB, mean rain attenuation
  double m_rainStdDev;       // dB, std dev of rain attenuation (log-normal)
  double m_shadowStdDev;     // dB, std dev of shadow fading (Gaussian)

  Ptr<NormalRandomVariable>      m_shadowRv;
  Ptr<NormalRandomVariable>      m_rainRv;
};

} // namespace ns3
#endif
