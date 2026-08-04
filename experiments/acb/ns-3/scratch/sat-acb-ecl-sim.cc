/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
/**
 * @file sat-acb-ecl-sim.cc
 * @brief Satellite IoT ACB comparison: No ACB vs Static ACB vs Dynamic ACB.
 *
 * Sweeps over UT count, packet interval, and packet size as control variables.
 * For each configuration, runs three ACB strategies and records collision rate.
 *
 * Usage:
 *   ./ns3 run "sat-acb-ecl-sim --simTime=60"
 *   ./ns3 run "sat-acb-ecl-sim --simTime=60 --sweepVar=interval"
 *   ./ns3 run "sat-acb-ecl-sim --simTime=60 --sweepVar=pktsize"
 */

#include "ns3/applications-module.h"
#include "ns3/core-module.h"
#include "ns3/internet-module.h"
#include "ns3/network-module.h"
#include "ns3/satellite-module.h"
#include "ns3/traffic-module.h"

#include <algorithm>
#include <fstream>
#include <string>
#include <vector>

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("sat-acb-ecl-sim");

float g_acb_factor     = 0.0f;

extern uint32_t g_realRachAttempts;
extern uint32_t g_realRachCollisions;

// ---- ACB strategies ----
enum AcbMode { ACB_NONE = 0, ACB_STATIC = 1, ACB_DYNAMIC_P = 2, ACB_DYNAMIC_STEP = 3 };

struct AcbState
{
    double        targetRate;
    double        alpha;       // Kp for P-controller, or fixed step size for step controller
    AcbMode       mode;
    double        warmupTime;
    uint32_t      prevAttempts;
    uint32_t      prevCollisions;
    std::ofstream tsCsv;
};

// Called once at end of warmup: reset counters so summary stats exclude warmup period
void
ResetCounters(AcbState* s)
{
    g_realRachAttempts   = 0;
    g_realRachCollisions = 0;
    s->prevAttempts      = 0;
    s->prevCollisions    = 0;
    NS_LOG_INFO("Warmup done — counters reset, stats collection started");
}

void
AcbController(AcbState* s)
{
    uint32_t dA = g_realRachAttempts  - s->prevAttempts;
    uint32_t dC = g_realRachCollisions - s->prevCollisions;
    s->prevAttempts   = g_realRachAttempts;
    s->prevCollisions = g_realRachCollisions;

    double measuredRate = (dA > 0) ? static_cast<double>(dC) / dA : 0.0;

    // P-controller: step proportional to error
    // Step controller: fixed step based on sign of error
    double error = measuredRate - s->targetRate;
    double newFactor;
    if (s->mode == ACB_DYNAMIC_P)
        newFactor = g_acb_factor + s->alpha * error;
    else  // ACB_DYNAMIC_STEP
        newFactor = g_acb_factor + (error > 0 ? s->alpha : -s->alpha);
    g_acb_factor = static_cast<float>(std::max(0.0, std::min(1.0, newFactor)));

    s->tsCsv << Simulator::Now().GetSeconds() << ","
             << g_acb_factor << ","
             << measuredRate << ","
             << dA << ","
             << dC << "\n";

    Simulator::Schedule(Seconds(1.0), &AcbController, s);
}

// ---- Run one scenario ----
static void
RunScenario(AcbMode          mode,
            float            staticFactor,
            double           simTime,
            double           warmupTime,
            uint32_t         utsPerBeam,
            uint32_t         intervalMs,
            uint32_t         pktSize,
            double           targetRate,
            double           alpha,
            const std::string& outDir,
            const std::string& sweepLabel,
            std::ofstream&   summaryCsv)
{
    g_realRachAttempts   = 0;
    g_realRachCollisions = 0;
    RngSeedManager::ResetNextStreamIndex();

    switch (mode)
    {
    case ACB_NONE:    g_acb_factor = 0.0f;        break;
    case ACB_STATIC:  g_acb_factor = staticFactor; break;
    case ACB_DYNAMIC_P:    g_acb_factor = 0.0f; break;
    case ACB_DYNAMIC_STEP: g_acb_factor = 0.0f; break;
    }

    const char* modeStr = (mode == ACB_NONE)    ? "none"
                        : (mode == ACB_STATIC)   ? "static"
                        : (mode == ACB_DYNAMIC_P) ? "dynamic_p"
                        :                           "dynamic_step";

    NS_LOG_INFO("=== mode=" << modeStr
                            << " uts=" << utsPerBeam
                            << " interval=" << intervalMs << "ms"
                            << " pktSize=" << pktSize << "B ===");

    auto simulationHelper = CreateObject<SimulationHelper>("sat-acb-ecl-sim");
    Config::SetDefault("ns3::SatHelper::PacketTraceEnabled", BooleanValue(false));

    SatPhyRxCarrierConf::ErrorModel em(SatPhyRxCarrierConf::EM_AVI);
    Config::SetDefault("ns3::SatUtHelper::FwdLinkErrorModel", EnumValue(em));
    Config::SetDefault("ns3::SatGwHelper::RtnLinkErrorModel", EnumValue(em));

    Config::SetDefault("ns3::SatBeamHelper::RandomAccessModel",
                       EnumValue(SatEnums::RA_MODEL_SLOTTED_ALOHA));
    Config::SetDefault("ns3::SatBeamHelper::RaInterferenceModel",
                       EnumValue(SatPhyRxCarrierConf::IF_PER_PACKET));
    Config::SetDefault("ns3::SatBeamHelper::RaCollisionModel",
                       EnumValue(SatPhyRxCarrierConf::RA_COLLISION_CHECK_AGAINST_SINR));

    Config::SetDefault("ns3::SatBeamScheduler::ControlSlotsEnabled", BooleanValue(false));
    Config::SetDefault("ns3::SatPhyRxCarrierConf::EnableRandomAccessDynamicLoadControl",
                       BooleanValue(false));
    Config::SetDefault(
        "ns3::SatPhyRxCarrierConf::RandomAccessAverageNormalizedOfferedLoadMeasurementWindowSize",
        UintegerValue(10));

    Config::SetDefault("ns3::SatLowerLayerServiceConf::RaService0_MaximumUniquePayloadPerBlock",
                       UintegerValue(3));
    Config::SetDefault("ns3::SatLowerLayerServiceConf::RaService0_MaximumConsecutiveBlockAccessed",
                       UintegerValue(6));
    Config::SetDefault("ns3::SatLowerLayerServiceConf::RaService0_MinimumIdleBlock",
                       UintegerValue(2));
    Config::SetDefault("ns3::SatLowerLayerServiceConf::RaService0_BackOffTimeInMilliSeconds",
                       UintegerValue(250));
    Config::SetDefault("ns3::SatLowerLayerServiceConf::RaService0_BackOffProbability",
                       UintegerValue(10000));
    Config::SetDefault("ns3::SatLowerLayerServiceConf::RaService0_HighLoadBackOffProbability",
                       UintegerValue(30000));
    Config::SetDefault("ns3::SatLowerLayerServiceConf::RaService0_NumberOfInstances",
                       UintegerValue(1));
    Config::SetDefault(
        "ns3::SatLowerLayerServiceConf::RaService0_AverageNormalizedOfferedLoadThreshold",
        DoubleValue(0.5));
    Config::SetDefault("ns3::SatLowerLayerServiceConf::DefaultControlRandomizationInterval",
                       TimeValue(MilliSeconds(100)));
    Config::SetDefault("ns3::SatRandomAccessConf::CrdsaSignalingOverheadInBytes",
                       UintegerValue(5));
    Config::SetDefault("ns3::SatRandomAccessConf::SlottedAlohaSignalingOverheadInBytes",
                       UintegerValue(3));

    for (const char* svc : {"DaService0", "DaService1", "DaService2", "DaService3"})
    {
        std::string base = std::string("ns3::SatLowerLayerServiceConf::") + svc;
        Config::SetDefault(base + "_ConstantAssignmentProvided", BooleanValue(false));
        Config::SetDefault(base + "_RbdcAllowed",                BooleanValue(false));
        Config::SetDefault(base + "_VolumeAllowed",              BooleanValue(false));
    }

    simulationHelper->SetSimulationTime(Seconds(simTime));
    simulationHelper->SetUserCountPerUt(1);
    simulationHelper->SetUtCountPerBeam(utsPerBeam);
    simulationHelper->SetBeamSet({1});
    simulationHelper->LoadScenario("geo-33E");
    simulationHelper->CreateSatScenario();

    simulationHelper->GetTrafficHelper()->AddCbrTraffic(
        SatTrafficHelper::RTN_LINK,
        SatTrafficHelper::UDP,
        MilliSeconds(intervalMs),
        pktSize,
        NodeContainer(Singleton<SatTopology>::Get()->GetGwUserNode(0)),
        Singleton<SatTopology>::Get()->GetUtUserNodes(),
        Seconds(0.1),
        Seconds(simTime + 1),
        Seconds(0.05));

    AcbState acbState;
    acbState.mode           = mode;
    acbState.targetRate     = targetRate;
    acbState.alpha          = alpha;
    acbState.warmupTime     = warmupTime;
    acbState.prevAttempts   = 0;
    acbState.prevCollisions = 0;

    std::string tsFile = outDir + "/ts_" + sweepLabel + "_" + modeStr + ".csv";
    acbState.tsCsv.open(tsFile);
    NS_ABORT_MSG_IF(!acbState.tsCsv.is_open(), "Could not open output file: " << tsFile);
    acbState.tsCsv << "time_s,acb_factor,collision_rate,attempts,collisions\n";

    // All modes reset counters after warmup for fair comparison
    Simulator::Schedule(Seconds(warmupTime), &ResetCounters, &acbState);

    if (mode == ACB_DYNAMIC_P || mode == ACB_DYNAMIC_STEP)
        Simulator::Schedule(Seconds(1.0), &AcbController, &acbState);

    simulationHelper->RunSimulation();
    acbState.tsCsv.close();

    double collRate = (g_realRachAttempts > 0)
                          ? static_cast<double>(g_realRachCollisions) / g_realRachAttempts
                          : 0.0;
    uint32_t successes = g_realRachAttempts - std::min(g_realRachAttempts, g_realRachCollisions);

    summaryCsv << modeStr << ","
               << utsPerBeam << ","
               << intervalMs << ","
               << pktSize << ","
               << g_realRachAttempts << ","
               << g_realRachCollisions << ","
               << successes << ","
               << collRate << ","
               << g_acb_factor << "\n";
    summaryCsv.flush();

    NS_LOG_INFO("  collisions=" << g_realRachCollisions
                                << "/" << g_realRachAttempts
                                << " rate=" << collRate
                                << " final_acb=" << g_acb_factor);

    Simulator::Destroy();
}

int
main(int argc, char* argv[])
{
    double      simTime     = 120.0;  // longer to allow convergence after warmup
    double      warmupTime  = 30.0;   // dynamic ACB converges during warmup; stats start after
    double      targetRate  = 0.1;
    double      alpha       = 1.0;   // proportional gain Kp: step = Kp * (measured - target)
    float       staticAcb   = 0.4f;
    std::string sweepVar    = "ut";    // "ut", "interval", or "pktsize"
    std::string outDir      = "results";
    uint32_t    seed        = 1;
    uint64_t    run         = 1;

    LogComponentEnable("sat-acb-ecl-sim", LOG_LEVEL_INFO);

    CommandLine cmd;
    cmd.AddValue("simTime",    "Simulation time (s)",                       simTime);
    cmd.AddValue("warmupTime", "Warmup period (s) before stats collection", warmupTime);
    cmd.AddValue("targetRate", "Target collision rate for dynamic ACB",      targetRate);
    cmd.AddValue("alpha",      "Proportional gain Kp for dynamic ACB P-controller", alpha);
    cmd.AddValue("staticAcb",  "Static ACB barring factor [0,1]",           staticAcb);
    cmd.AddValue("sweepVar",   "Variable to sweep: ut / interval / pktsize", sweepVar);
    cmd.AddValue("outDir",     "Output directory",                          outDir);
    cmd.AddValue("seed",       "Global RNG seed",                           seed);
    cmd.AddValue("run",        "Independent RNG run number",                run);
    cmd.Parse(argc, argv);

    NS_ABORT_MSG_IF(simTime <= 0.0 || warmupTime < 0.0 || warmupTime >= simTime,
                    "Require simTime > 0 and 0 <= warmupTime < simTime");
    NS_ABORT_MSG_IF(targetRate < 0.0 || targetRate > 1.0 || alpha <= 0.0,
                    "Require targetRate in [0,1] and alpha > 0");
    NS_ABORT_MSG_IF(staticAcb < 0.0f || staticAcb > 1.0f || outDir.empty(),
                    "Require staticAcb in [0,1] and a non-empty outDir");
    NS_ABORT_MSG_IF(seed == 0, "Require seed > 0");
    NS_ABORT_MSG_IF(sweepVar != "ut" && sweepVar != "interval" && sweepVar != "pktsize",
                    "Unknown sweepVar: " << sweepVar << ". Use: ut / interval / pktsize");

    RngSeedManager::SetSeed(seed);
    RngSeedManager::SetRun(run);
    SystemPath::MakeDirectories(outDir);

    std::ofstream summaryCsv(outDir + "/acb_summary_" + sweepVar + ".csv");
    NS_ABORT_MSG_IF(!summaryCsv.is_open(), "Could not open summary CSV in " << outDir);
    summaryCsv << "acb_mode,ut_count,interval_ms,pkt_size,"
                  "total_attempts,total_collisions,successes,collision_rate,final_acb_factor\n";

    // ---- Sweep configurations ----
    // Fixed defaults
    const uint32_t DEF_UT  = 40;
    const uint32_t DEF_IV  = 200;
    const uint32_t DEF_PKT = 20;

    std::vector<uint32_t> utSweep       = {20, 40, 60, 80, 100, 120};
    std::vector<uint32_t> intervalSweep = {50, 100, 200, 400, 800};
    std::vector<uint32_t> pktsizeSweep  = {10, 20, 50, 100, 200};

    auto runAll = [&](uint32_t uts, uint32_t iv, uint32_t pkt, const std::string& label) {
        RunScenario(ACB_NONE,         0.0f,      simTime, warmupTime, uts, iv, pkt, targetRate, alpha,  outDir, label, summaryCsv);
        RunScenario(ACB_STATIC,       staticAcb, simTime, warmupTime, uts, iv, pkt, targetRate, alpha,  outDir, label, summaryCsv);
        RunScenario(ACB_DYNAMIC_P,    0.0f,      simTime, warmupTime, uts, iv, pkt, targetRate, alpha,  outDir, label, summaryCsv);
        RunScenario(ACB_DYNAMIC_STEP, 0.0f,      simTime, warmupTime, uts, iv, pkt, targetRate, 0.02,   outDir, label, summaryCsv);
    };

    if (sweepVar == "ut")
    {
        for (uint32_t uts : utSweep)
        {
            std::string label = "ut" + std::to_string(uts);
            runAll(uts, DEF_IV, DEF_PKT, label);
        }
    }
    else if (sweepVar == "interval")
    {
        for (uint32_t iv : intervalSweep)
        {
            std::string label = "iv" + std::to_string(iv);
            runAll(DEF_UT, iv, DEF_PKT, label);
        }
    }
    else if (sweepVar == "pktsize")
    {
        for (uint32_t pkt : pktsizeSweep)
        {
            std::string label = "ps" + std::to_string(pkt);
            runAll(DEF_UT, DEF_IV, pkt, label);
        }
    }
    summaryCsv.close();
    NS_LOG_INFO("Done. Results in " << outDir << "/acb_summary_" << sweepVar << ".csv");
    return 0;
}
