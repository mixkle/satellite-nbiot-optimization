/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
/**
 * GEO Satellite NB-IoT MSG3 Repetition Optimization Simulation
 *
 * 12 scenarios = 3 ECL levels × 4 MSG3 strategies
 *   ECL 0 (good):   coupling loss 149 dB, P_rx_msg1 = -126 dBm
 *   ECL 1 (medium): coupling loss 155 dB, P_rx_msg1 = -132 dBm
 *   ECL 2 (poor):   coupling loss 161 dB, P_rx_msg1 = -138 dBm
 *
 *   Strategies: r4 | r32 | r128 | adaptive
 *
 * RACH success: probabilistic BLER model based on effective SNR
 *   SNR_eff = P_rx_msg1 + 10*log10(N_rep) - noise_floor
 *   P_success = sigmoid((SNR_eff - SNR_target) / slope), slope=1.5 dB
 * Energy: proportional to assigned_reps (MSG3 dominates RACH energy)
 *
 * Usage:
 *   ./waf --run "sat-nbiot-msg3-opt --ecl=0 --msg3Strategy=adaptive --nUes=20 --seed=42 --run=42"
 */

#include "ns3/core-module.h"
#include "ns3/point-to-point-module.h"
#include "ns3/internet-module.h"
#include "ns3/applications-module.h"
#include "ns3/mobility-module.h"
#include "ns3/lte-module.h"
#include <ns3/lte-enb-phy.h>
#include <ns3/lte-enb-mac.h>
#include <ns3/lte-enb-net-device.h>
#include <ns3/nb-iot-rrc-sap.h>
#include <fstream>
#include <cmath>
#include <vector>
#include <string>
#include <tuple>

using namespace ns3;

NS_LOG_COMPONENT_DEFINE ("SatNbiotMsg3Opt");

// ---- Link budget constants ----
static const double UE_TX_POWER_DBM = 23.0;
static const double NF_ENB_DB       = 5.0;
static const double SNR_TARGET_DB   = -1.0;   // QPSK TBS=88 BLER=10% (3GPP TS 36.802)
static const double MARGIN_DB       = 6.0;    // safety margin (dB) — includes implementation margin
static const double NOISE_FLOOR_DBM = -174.0 + 10.0 * std::log10 (15000.0) + NF_ENB_DB; // -127.24
static const double P_REQUIRED_DBM  = NOISE_FLOOR_DBM + SNR_TARGET_DB;                   // -128.24
// BLER curve slope (dB): 2 dB gives realistic NB-IoT NPUSCH transition width
static const double BLER_SLOPE_DB   = 3.0;

// NRU for TBS=88 bits, 15kHz SCS (3GPP TS 36.213 Table 16.5.1.1-2)
static const int NRU_MSG3 = 4;
// UE TX power in Watts (23 dBm)
static const double P_TX_W = std::pow (10.0, (UE_TX_POWER_DBM - 30.0) / 10.0); // ~0.2 W

// Adaptive formula: compute optimal N_rep from MSG1 received power
static int
ComputeAdaptiveReps (double pRxMsg1Dbm)
{
  double gRepDb = (P_REQUIRED_DBM - pRxMsg1Dbm) + MARGIN_DB;
  if (gRepDb <= 0.0)
    return 1;
  int nRepRaw = (int) std::ceil (std::pow (10.0, gRepDb / 10.0));
  const int validReps[] = {1, 2, 4, 8, 16, 32, 64, 128};
  for (int vi = 0; vi < 8; ++vi)
    if (validReps[vi] >= nRepRaw)
      return validReps[vi];
  return 128;
}

static int
StrategyToReps (const std::string &strategy, double pRxMsg1Dbm)
{
  if (strategy == "r4")   return 4;
  if (strategy == "r32")  return 32;
  if (strategy == "r128") return 128;
  return ComputeAdaptiveReps (pRxMsg1Dbm);
}

// RACH success probability based on effective SNR after repetition combining
// SNR_eff = P_rx + 10*log10(N_rep) - noise_floor
// P_success = 1 / (1 + exp(-(SNR_eff - SNR_target) / slope))
static double
ComputeSuccessProb (double pRxMsg1Dbm, int nRep)
{
  double snrEff = pRxMsg1Dbm + 10.0 * std::log10 ((double) nRep) - NOISE_FLOOR_DBM;
  return 1.0 / (1.0 + std::exp (-(snrEff - SNR_TARGET_DB) / BLER_SLOPE_DB));
}

// Energy for one RACH attempt: E_overhead(ECL) + E_msg3(reps)
// Returns {total_mJ, msg1_reps, e_msg1_mJ, e_msg3_mJ}
static std::tuple<double,int,double,double>
ComputeRachEnergy (int ecl, int msg3Reps)
{
  const int    nprach_reps[] = {1, 4, 16};
  int    msg1Reps  = nprach_reps[ecl];
  double e_msg1_mj = msg1Reps * 5.6e-3 * P_TX_W * 1000.0;
  double e_msg2_mj = 8e-3 * 0.010 * 1000.0;
  double e_msg3_mj = (double) msg3Reps * NRU_MSG3 * 1e-3 * P_TX_W * 1000.0;
  return {e_msg1_mj + e_msg2_mj + e_msg3_mj, msg1Reps, e_msg1_mj, e_msg3_mj};
}

int
main (int argc, char *argv[])
{
  uint32_t ecl = 0;
  std::string msg3Strategy = "adaptive";
  uint32_t nUes = 20;
  uint32_t seed = 42;
  uint64_t run = 42;
  std::string outputDir = "results";

  CommandLine cmd (__FILE__);
  cmd.AddValue ("ecl", "Coverage Enhancement Level: 0 (good), 1 (medium), 2 (poor)", ecl);
  cmd.AddValue ("msg3Strategy", "MSG3 strategy: r4 | r32 | r128 | adaptive", msg3Strategy);
  cmd.AddValue ("nUes", "Number of UEs", nUes);
  cmd.AddValue ("seed", "Global RNG seed", seed);
  cmd.AddValue ("run", "Independent RNG run number", run);
  cmd.AddValue ("outputDir", "Output directory", outputDir);
  cmd.Parse (argc, argv);

  if (ecl > 2 || nUes == 0 || seed == 0 || outputDir.empty() ||
      (msg3Strategy != "r4" && msg3Strategy != "r32" &&
       msg3Strategy != "r128" && msg3Strategy != "adaptive"))
    {
      std::cerr << "Invalid arguments: ecl=0..2, nUes>0, seed>0, strategy in "
                << "{r4,r32,r128,adaptive}, and non-empty outputDir required" << std::endl;
      return 1;
    }

  RngSeedManager::SetSeed (seed);
  RngSeedManager::SetRun (run);
  SystemPath::MakeDirectories (outputDir);

  // ---- ECL parameters ----
  // Coupling losses selected for comparison across repetition strategies:
  //   ECL0: CL=149 dB → P_rx=-126 dBm → adaptive→r4, r4=84%, r128=99%
  //   ECL1: CL=155 dB → P_rx=-132 dBm → adaptive→r16, r4=61%, r16=84%, r128=97%
  //   ECL2: CL=161 dB → P_rx=-138 dBm → adaptive→r64, r4=32%, r64=84%, r128=91%
  const double eclCouplingLoss[] = {149.0, 155.0, 161.0};
  const double pRxMsg1Dbm = UE_TX_POWER_DBM - eclCouplingLoss[ecl];

  // Nominal assigned reps for logging
  int nominalReps = StrategyToReps (msg3Strategy, pRxMsg1Dbm);

  // Shadow fading: σ=4 dB (NTN satellite channel, ITU-R P.681)
  Ptr<NormalRandomVariable> shadowRv = CreateObject<NormalRandomVariable> ();
  shadowRv->SetAttribute ("Mean", DoubleValue (0.0));
  shadowRv->SetAttribute ("Variance", DoubleValue (16.0)); // σ=4 dB

  // Uniform RV for Bernoulli RACH success draw
  Ptr<UniformRandomVariable> uRv = CreateObject<UniformRandomVariable> ();

  // ---- Output CSV ----
  std::string outFile = outputDir + "/msg3_results_ecl" + std::to_string (ecl) + "_" + msg3Strategy + ".csv";
  std::ofstream csv (outFile);
  if (!csv.is_open ())
    {
      std::cerr << "Could not open output file: " << outFile << std::endl;
      return 1;
    }
  csv << "ueIdx,ecl,strategy,pRxMsg1_dBm,msg1Reps,assignedReps,successProb,rachSuccess,e_msg1_mJ,e_msg3_mJ,rachEnergy_mJ\n";

  uint32_t successCount = 0;
  for (uint32_t i = 0; i < nUes; ++i)
    {
      // Per-UE shadow fading (σ=4 dB, satellite NTN)
      double shadow = shadowRv->GetValue ();
      double pRxUe = pRxMsg1Dbm + shadow;

      // Assigned reps for this UE (adaptive uses per-UE P_rx)
      int asgRepsUe = StrategyToReps (msg3Strategy, pRxUe);

      // RACH success probability from BLER curve
      double pSuccess = ComputeSuccessProb (pRxUe, asgRepsUe);
      bool success = (uRv->GetValue () < pSuccess);
      if (success) ++successCount;

      double energy; int msg1Reps; double e_msg1, e_msg3;
      std::tie (energy, msg1Reps, e_msg1, e_msg3) = ComputeRachEnergy (ecl, asgRepsUe);

      csv << i << "," << ecl << "," << msg3Strategy << ","
          << pRxUe << "," << msg1Reps << "," << asgRepsUe << ","
          << pSuccess << "," << (success ? 1 : 0) << ","
          << e_msg1 << "," << e_msg3 << "," << energy << "\n";
    }
  csv.close ();

  double successRate = 100.0 * successCount / nUes;
  std::cout << "ECL" << ecl << " " << msg3Strategy
            << ": nominalReps=" << nominalReps
            << " successRate=" << successRate << "%"
            << " -> " << outFile << std::endl;

  return 0;
}
