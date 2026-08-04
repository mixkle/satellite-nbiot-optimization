/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
#include "geo-satellite-propagation-loss-model.h"
#include "ns3/log.h"
#include "ns3/double.h"
#include "ns3/mobility-model.h"
#include <cmath>

namespace ns3 {

NS_LOG_COMPONENT_DEFINE ("GeoSatellitePropagationLossModel");
NS_OBJECT_ENSURE_REGISTERED (GeoSatellitePropagationLossModel);

TypeId
GeoSatellitePropagationLossModel::GetTypeId (void)
{
  static TypeId tid = TypeId ("ns3::GeoSatellitePropagationLossModel")
    .SetParent<PropagationLossModel> ()
    .SetGroupName ("Propagation")
    .AddConstructor<GeoSatellitePropagationLossModel> ()
    .AddAttribute ("Frequency", "Carrier frequency in Hz",
                   DoubleValue (2.0e9),
                   MakeDoubleAccessor (&GeoSatellitePropagationLossModel::m_frequency),
                   MakeDoubleChecker<double> ())
    .AddAttribute ("AtmosphericLoss", "Fixed atmospheric gaseous attenuation (dB)",
                   DoubleValue (0.5),
                   MakeDoubleAccessor (&GeoSatellitePropagationLossModel::m_atmLoss),
                   MakeDoubleChecker<double> (0.0))
    .AddAttribute ("RainAttenuationMean", "Mean rain attenuation (dB)",
                   DoubleValue (2.0),
                   MakeDoubleAccessor (&GeoSatellitePropagationLossModel::m_rainMean),
                   MakeDoubleChecker<double> (0.0))
    .AddAttribute ("RainAttenuationStdDev", "Std dev of rain attenuation (dB)",
                   DoubleValue (1.5),
                   MakeDoubleAccessor (&GeoSatellitePropagationLossModel::m_rainStdDev),
                   MakeDoubleChecker<double> (0.0))
    .AddAttribute ("ShadowFadingStdDev", "Std dev of shadow fading (dB)",
                   DoubleValue (3.0),
                   MakeDoubleAccessor (&GeoSatellitePropagationLossModel::m_shadowStdDev),
                   MakeDoubleChecker<double> (0.0));
  return tid;
}

GeoSatellitePropagationLossModel::GeoSatellitePropagationLossModel ()
{
  m_shadowRv = CreateObject<NormalRandomVariable> ();
  m_shadowRv->SetAttribute ("Mean", DoubleValue (0.0));
  m_shadowRv->SetAttribute ("Variance", DoubleValue (1.0)); // scaled by m_shadowStdDev at use

  m_rainRv = CreateObject<NormalRandomVariable> ();
  m_rainRv->SetAttribute ("Mean", DoubleValue (0.0));
  m_rainRv->SetAttribute ("Variance", DoubleValue (1.0));
}

double
GeoSatellitePropagationLossModel::DoCalcRxPower (double txPowerDbm,
                                                  Ptr<MobilityModel> a,
                                                  Ptr<MobilityModel> b) const
{
  double dist = a->GetDistanceFrom (b);
  if (dist <= 0.0)
    {
      return txPowerDbm;
    }

  // Free-space path loss (Friis)
  double lambda = 3.0e8 / m_frequency;
  double fspl = 20.0 * std::log10 (4.0 * M_PI * dist / lambda);

  // Rain attenuation: log-normal, sample from N(mean, stddev)
  double rainLoss = m_rainMean + m_rainStdDev * m_rainRv->GetValue ();
  if (rainLoss < 0.0) rainLoss = 0.0;

  // Shadow fading: zero-mean Gaussian
  double shadow = m_shadowStdDev * m_shadowRv->GetValue ();

  double totalLoss = fspl + m_atmLoss + rainLoss + shadow;

  NS_LOG_DEBUG ("GeoSat: dist=" << dist << " m, FSPL=" << fspl
                << " dB, rain=" << rainLoss << " dB, shadow=" << shadow
                << " dB, total=" << totalLoss << " dB");

  return txPowerDbm - totalLoss;
}

int64_t
GeoSatellitePropagationLossModel::DoAssignStreams (int64_t stream)
{
  m_shadowRv->SetStream (stream);
  m_rainRv->SetStream (stream + 1);
  return 2;
}

} // namespace ns3
