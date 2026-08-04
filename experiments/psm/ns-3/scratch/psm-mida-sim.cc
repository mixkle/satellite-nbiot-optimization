/* -*-  Mode: C++; c-file-style: "gnu"; indent-tabs-mode:nil; -*- */
/*
 * NB-IoT PSM MIDA Optimization Simulation
 * GEO Satellite scenario with MMPP traffic and dynamic T3324 adjustment
 *
 * Delivery model: A DL packet is "delivered" if, when it arrives at the eNB
 * (after satellite delay D_total), the UE is still in IDLE_SUSPEND_EDRX
 * (T3324 window active). If the UE has already transitioned to IDLE_SUSPEND_PSM,
 * the packet is "lost" (paging timeout).
 *
 * Strategies:
 *   0 = MIDA (dynamic, TCP-inspired)
 *   1 = Static Conservative (T3324=120s)
 *   2 = Static Aggressive   (T3324=8s)
 *   3 = Oracle (T3324 = D_total + 0.1s, perfect knowledge)
 *   4 = Static Moderate     (T3324=16s)
 */

#include "ns3/core-module.h"
#include "ns3/point-to-point-module.h"
#include "ns3/internet-module.h"
#include "ns3/applications-module.h"
#include "ns3/mobility-module.h"
#include "ns3/config-store-module.h"
#include "ns3/random-variable-stream.h"
#include "ns3/lte-module.h"
#include <ns3/winner-plus-propagation-loss-model.h>
#include "ns3/nb-iot-energy.h"

#include <fstream>
#include <sstream>
#include <map>
#include <vector>
#include <algorithm>
#include <cmath>

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("PsmMidaSim");

// ============================================================
// Per-UE delivery tracker
// ============================================================
struct UeDeliveryTracker {
  uint32_t sent{0};
  uint32_t delivered{0};
};

// Global delivery counters (indexed by UE index)
static std::vector<UeDeliveryTracker> g_delivery;
static uint8_t g_strategy = 0;
// Per-UE current T3324 (seconds) for delivery check in non-MIDA strategies
static std::vector<double> g_t3324Cur;

// ============================================================
// Satellite delay computation
// D_prop: GEO one-way propagation Uniform(250ms,280ms)
// D_mac:  NB-IoT MAC scheduling Uniform(1s,10s)
// D_queue (burst only): Pareto(alpha=1.5, xm=5s) via inverse CDF
// ============================================================
static double ComputeDTotal(Ptr<UniformRandomVariable> propRv,
                            Ptr<UniformRandomVariable> macRv,
                            Ptr<UniformRandomVariable> paretoRv,
                            bool burstState) {
  double dProp = propRv->GetValue(0.250, 0.280);
  double dMac  = macRv->GetValue(1.0, 10.0);
  double dQueue = 0.0;
  if (burstState) {
    // Pareto inverse CDF: X = xm / U^(1/alpha), alpha=1.5, xm=5s
    double u = paretoRv->GetValue(0.0, 1.0);
    if (u < 1e-9) u = 1e-9;
    dQueue = 5.0 / std::pow(u, 1.0/1.5);
    if (dQueue > 120.0) dQueue = 120.0;  // cap at 2 minutes
  }
  return dProp + dMac + dQueue;
}

// ============================================================
// Delivery check callback: called D_total after packet generation
// ============================================================
static void CheckDelivery(uint32_t ueIdx, uint64_t imsi,
                          Ptr<LteEnbRrc> enbRrc,
                          Ptr<LteUeRrc> ueRrc,
                          double dTotal) {
  g_delivery[ueIdx].sent++;

  double curT3324 = g_t3324Cur[ueIdx];
  bool delivered = (curT3324 > dTotal);

  if (g_strategy == 3) {
    // Oracle: T3324 = D_total + 0.1s (perfect knowledge), always delivered
    delivered = true;
    double oracleT3324 = dTotal + 0.1;
    g_t3324Cur[ueIdx] = oracleT3324;
    ueRrc->SetT3324(Seconds(oracleT3324));
  } else if (g_strategy == 0) {
    // MIDA: update based on success/failure
    auto &resumedMap = enbRrc->GetImsiResumedMap();
    auto it = resumedMap.find(imsi);
    if (it != resumedMap.end() && it->second) {
      it->second->MidaUpdate(delivered);
      double newT3324 = it->second->GetMidaT3324().GetSeconds();
      g_t3324Cur[ueIdx] = newT3324;
      ueRrc->SetT3324(Seconds(newT3324));
    }
  }

  if (delivered) g_delivery[ueIdx].delivered++;
}

// ============================================================
// MMPP Traffic Generator (state-based, no actual UDP)
// ============================================================
class MmppTrafficApp : public Application {
public:
  static TypeId GetTypeId() {
    static TypeId tid = TypeId("MmppTrafficApp").SetParent<Application>().AddConstructor<MmppTrafficApp>();
    return tid;
  }
  MmppTrafficApp() : m_state(0) {}

  void Setup(uint32_t ueIdx, uint64_t imsi,
             Ptr<LteEnbRrc> enbRrc, Ptr<LteUeRrc> ueRrc) {
    m_ueIdx = ueIdx;
    m_imsi = imsi;
    m_enbRrc = enbRrc;
    m_ueRrc = ueRrc;
  }

private:
  void StartApplication() override {
    m_propRv   = CreateObject<UniformRandomVariable>();
    m_macRv    = CreateObject<UniformRandomVariable>();
    m_paretoRv = CreateObject<UniformRandomVariable>();
    m_arrivalRv = CreateObject<ExponentialRandomVariable>();
    m_holdRv    = CreateObject<ExponentialRandomVariable>();
    m_state = 0;
    ScheduleStateTransition();
    ScheduleNextPacket();
  }

  void StopApplication() override {
    m_nextPkt.Cancel();
    m_nextState.Cancel();
  }

  void ScheduleStateTransition() {
    double holdMean = (m_state == 0) ? 1800.0 : 600.0;  // idle=30min, burst=10min
    m_holdRv->SetAttribute("Mean", DoubleValue(holdMean));
    m_nextState = Simulator::Schedule(Seconds(m_holdRv->GetValue()),
                                      &MmppTrafficApp::TransitionState, this);
  }

  void TransitionState() {
    m_state = 1 - m_state;
    ScheduleStateTransition();
    m_nextPkt.Cancel();
    ScheduleNextPacket();
  }

  void ScheduleNextPacket() {
    double rateMean = (m_state == 0) ? 60.0 : 6.0;  // idle=1pkt/min, burst=10pkt/min
    m_arrivalRv->SetAttribute("Mean", DoubleValue(rateMean));
    m_nextPkt = Simulator::Schedule(Seconds(m_arrivalRv->GetValue()),
                                    &MmppTrafficApp::GeneratePacket, this);
  }

  void GeneratePacket() {
    double dTotal = ComputeDTotal(m_propRv, m_macRv, m_paretoRv, m_state == 1);
    Simulator::Schedule(Seconds(dTotal), &CheckDelivery,
                        m_ueIdx, m_imsi, m_enbRrc, m_ueRrc, dTotal);
    ScheduleNextPacket();
  }

  uint32_t m_ueIdx{0};
  uint64_t m_imsi{0};
  Ptr<LteEnbRrc> m_enbRrc;
  Ptr<LteUeRrc>  m_ueRrc;
  int m_state;
  EventId m_nextPkt;
  EventId m_nextState;
  Ptr<UniformRandomVariable> m_propRv;
  Ptr<UniformRandomVariable> m_macRv;
  Ptr<UniformRandomVariable> m_paretoRv;
  Ptr<ExponentialRandomVariable> m_arrivalRv;
  Ptr<ExponentialRandomVariable> m_holdRv;
};

NS_OBJECT_ENSURE_REGISTERED(MmppTrafficApp);

// ============================================================
// T3324 logger helper
// ============================================================
struct T3324LogEntry { double time_s; uint32_t ue; double t3324_s; };
static std::vector<T3324LogEntry> g_t3324Log;

static void LogT3324(uint32_t numUes, Time simTime) {
  double now = Simulator::Now().GetSeconds();
  for (uint32_t i = 0; i < numUes; i++) {
    g_t3324Log.push_back({now, i, g_t3324Cur[i]});
  }
  if (Simulator::Now() + Seconds(60) < simTime)
    Simulator::Schedule(Seconds(60), &LogT3324, numUes, simTime);
}

// ============================================================
// Main simulation
// ============================================================
int main(int argc, char *argv[]) {
  Time simTime = Hours(6);
  uint32_t numUes = 20;
  uint32_t seed = 1;
  uint8_t strategy = 0;
  std::string outputDir = "results";
  int32_t t3412Ms = 300000; // 5 minutes
  int32_t t3324Ms = 20000;  // 20s initial (MIDA); overridden per strategy below

  CommandLine cmd(__FILE__);
  cmd.AddValue("simTime",   "Simulation duration",          simTime);
  cmd.AddValue("numUes",    "Number of UE nodes",           numUes);
  cmd.AddValue("seed",      "Random seed",                  seed);
  cmd.AddValue("strategy",  "0=MIDA 1=Conservative 2=Aggressive 3=Oracle 4=Moderate", strategy);
  cmd.AddValue("outputDir", "Output directory",             outputDir);
  cmd.AddValue("t3412Ms",   "T3412 in ms",                  t3412Ms);
  cmd.Parse(argc, argv);

  if (numUes == 0 || strategy > 4 || seed == 0 || simTime <= Seconds(1) ||
      t3412Ms <= 0 || outputDir.empty()) {
    std::cerr << "Invalid arguments: require numUes>0, strategy=0..4, seed>0, "
              << "simTime>1s, t3412Ms>0, and a non-empty outputDir" << std::endl;
    return 1;
  }

  g_strategy = strategy;
  g_delivery.assign(numUes, UeDeliveryTracker{});
  g_t3324Log.clear();

  // Set UE-side T3324 per strategy (affects energy model)
  switch(strategy) {
    case 1: t3324Ms = 120000; break; // Conservative: 120s
    case 2: t3324Ms = 8000;   break; // Aggressive: 8s
    case 4: t3324Ms = 16000;  break; // Moderate: 16s
    // MIDA(0) and Oracle(3) start at 20s, updated dynamically
    default: t3324Ms = 20000; break;
  }

  // Initialize per-UE T3324 tracking
  g_t3324Cur.assign(numUes, t3324Ms / 1000.0);

  RngSeedManager::SetSeed(seed);
  RngSeedManager::SetRun(seed);

  SystemPath::MakeDirectories(outputDir);

  std::string stratName;
  switch(strategy) {
    case 0: stratName = "mida"; break;
    case 1: stratName = "conservative"; break;
    case 2: stratName = "aggressive"; break;
    case 3: stratName = "oracle"; break;
    case 4: stratName = "moderate"; break;
    default: stratName = "unknown"; break;
  }

  // ---- LTE/EPC setup ----
  Ptr<LteHelper> lteHelper = CreateObject<LteHelper>();
  Ptr<PointToPointEpcHelper> epcHelper = CreateObject<PointToPointEpcHelper>();
  lteHelper->SetEpcHelper(epcHelper);
  lteHelper->SetEnbAntennaModelType("ns3::IsotropicAntennaModel");
  lteHelper->SetUeAntennaModelType("ns3::IsotropicAntennaModel");
  lteHelper->SetAttribute("PathlossModel", StringValue("ns3::WinnerPlusPropagationLossModel"));
  lteHelper->SetPathlossModelAttribute("HeightBasestation", DoubleValue(50));
  lteHelper->SetPathlossModelAttribute("Environment", EnumValue(UMaEnvironment));
  lteHelper->SetPathlossModelAttribute("LineOfSight", BooleanValue(false));
  Config::SetDefault("ns3::LteHelper::UseIdealRrc", BooleanValue(false));
  Config::SetDefault("ns3::LteSpectrumPhy::CtrlErrorModelEnabled", BooleanValue(false));
  Config::SetDefault("ns3::LteSpectrumPhy::DataErrorModelEnabled", BooleanValue(false));

  Config::SetDefault("ns3::LteEnbRrc::T3324",       IntegerValue(t3324Ms));
  Config::SetDefault("ns3::LteEnbRrc::T3412",       IntegerValue(t3412Ms));
  Config::SetDefault("ns3::LteEnbRrc::EnablePSM",   BooleanValue(true));
  Config::SetDefault("ns3::LteEnbRrc::PsmStrategy", UintegerValue(strategy));

  // ---- Remote host (needed for EPC setup) ----
  Ptr<Node> pgw = epcHelper->GetPgwNode();
  NodeContainer remoteHostContainer;
  remoteHostContainer.Create(1);
  Ptr<Node> remoteHost = remoteHostContainer.Get(0);
  InternetStackHelper internet;
  internet.Install(remoteHostContainer);

  PointToPointHelper p2ph;
  p2ph.SetDeviceAttribute("DataRate", DataRateValue(DataRate("100Gb/s")));
  p2ph.SetDeviceAttribute("Mtu", UintegerValue(1500));
  p2ph.SetChannelAttribute("Delay", TimeValue(MilliSeconds(1)));
  NetDeviceContainer internetDevices = p2ph.Install(pgw, remoteHost);
  Ipv4AddressHelper ipv4h;
  ipv4h.SetBase("1.0.0.0", "255.0.0.0");
  ipv4h.Assign(internetDevices);

  // ---- eNB ----
  NodeContainer enbNodes;
  enbNodes.Create(1);
  double cellsize = 2500.0;
  Ptr<ListPositionAllocator> enbPos = CreateObject<ListPositionAllocator>();
  enbPos->Add(Vector(cellsize/2, cellsize/2, 25));
  MobilityHelper mobilityEnb;
  mobilityEnb.SetMobilityModel("ns3::ConstantPositionMobilityModel");
  mobilityEnb.SetPositionAllocator(enbPos);
  mobilityEnb.Install(enbNodes);

  // ---- UEs ----
  NodeContainer ueNodes;
  ueNodes.Create(numUes);
  ObjectFactory posFactory;
  posFactory.SetTypeId("ns3::UniformDiscPositionAllocator");
  posFactory.Set("X", StringValue(std::to_string(cellsize/2)));
  posFactory.Set("Y", StringValue(std::to_string(cellsize/2)));
  posFactory.Set("Z", DoubleValue(1.5));
  posFactory.Set("rho", DoubleValue(cellsize/2));
  Ptr<PositionAllocator> uePositionAlloc = posFactory.Create()->GetObject<PositionAllocator>();
  Ptr<ListPositionAllocator> uePos = CreateObject<ListPositionAllocator>();
  for (uint32_t i = 0; i < numUes; i++) uePos->Add(uePositionAlloc->GetNext());
  MobilityHelper mobilityUe;
  mobilityUe.SetMobilityModel("ns3::ConstantPositionMobilityModel");
  mobilityUe.SetPositionAllocator(uePos);
  mobilityUe.Install(ueNodes);

  // ---- Install LTE devices ----
  NetDeviceContainer enbLteDevs = lteHelper->InstallEnbDevice(enbNodes);
  NetDeviceContainer ueLteDevs  = lteHelper->InstallUeDevice(ueNodes);

  internet.Install(ueNodes);
  Ipv4InterfaceContainer ueIpIface = epcHelper->AssignUeIpv4Address(NetDeviceContainer(ueLteDevs));
  Ipv4StaticRoutingHelper ipv4RoutingHelper;
  for (uint32_t u = 0; u < ueNodes.GetN(); u++) {
    Ptr<Ipv4StaticRouting> ueStaticRouting =
        ipv4RoutingHelper.GetStaticRouting(ueNodes.Get(u)->GetObject<Ipv4>());
    ueStaticRouting->SetDefaultRoute(epcHelper->GetUeDefaultGatewayAddress(), 1);
  }

  // ---- Get eNB RRC pointer ----
  Ptr<LteEnbNetDevice> enbDev = enbLteDevs.Get(0)->GetObject<LteEnbNetDevice>();
  Ptr<LteEnbRrc> enbRrc = enbDev->GetRrc();

  // ---- Attach UEs and install MMPP apps ----
  Ptr<UniformRandomVariable> startJitter = CreateObject<UniformRandomVariable>();

  for (uint32_t i = 0; i < numUes; i++) {
    lteHelper->AttachSuspendedNb(ueLteDevs.Get(i), enbLteDevs.Get(0));

    // Set UE-side PSM timers
    Ptr<LteUeNetDevice> ueDev_i = ueLteDevs.Get(i)->GetObject<LteUeNetDevice>();
    Ptr<LteUeRrc> ueRrc_i = ueDev_i->GetRrc();
    ueRrc_i->SetT3412(MilliSeconds(t3412Ms));
    ueRrc_i->SetT3324(MilliSeconds(t3324Ms));

    uint64_t imsi = ueDev_i->GetImsi();
    double startMs = startJitter->GetValue(100, 5000);

    Ptr<MmppTrafficApp> mmpp = CreateObject<MmppTrafficApp>();
    mmpp->Setup(i, imsi, enbRrc, ueRrc_i);
    remoteHost->AddApplication(mmpp);
    mmpp->SetStartTime(MilliSeconds(startMs));
    mmpp->SetStopTime(simTime - Seconds(1));
  }

  // ---- T3324 evolution logging ----
  Simulator::Schedule(Seconds(60), &LogT3324, numUes, simTime);

  // ---- Run ----
  Simulator::Stop(simTime);
  Simulator::Run();

  // ---- Collect results ----
  uint32_t totalSent = 0, totalDelivered = 0;
  double totalEnergy = 0.0;

  std::string csvFile = outputDir + "/" + stratName + "_seed" + std::to_string(seed) + ".csv";
  std::ofstream csv(csvFile);
  if (!csv.is_open()) {
    std::cerr << "Could not open output file: " << csvFile << std::endl;
    Simulator::Destroy();
    return 1;
  }
  csv << "ue,sent,delivered,energy_J\n";

  for (uint32_t i = 0; i < numUes; i++) {
    uint32_t sent = g_delivery[i].sent;
    uint32_t delivered = g_delivery[i].delivered;
    Ptr<LteUeNetDevice> ueDev = ueLteDevs.Get(i)->GetObject<LteUeNetDevice>();
    Ptr<LteUeRrc> ueRrc = ueDev->GetRrc();
    double energy = 18000.0 - ueRrc->m_energyModel.GetEnergyRemaining();
    csv << i << "," << sent << "," << delivered << "," << energy << "\n";
    totalSent += sent;
    totalDelivered += delivered;
    totalEnergy += energy;
  }
  csv.close();

  std::string summaryFile = outputDir + "/" + stratName + "_seed" + std::to_string(seed) + "_summary.csv";
  std::ofstream summary(summaryFile);
  if (!summary.is_open()) {
    std::cerr << "Could not open output file: " << summaryFile << std::endl;
    Simulator::Destroy();
    return 1;
  }
  summary << "strategy,seed,total_sent,total_delivered,ddr,avg_energy_J\n";
  double ddr = (totalSent > 0) ? (double)totalDelivered / totalSent : 0.0;
  double avgEnergy = totalEnergy / numUes;
  summary << stratName << "," << seed << "," << totalSent << "," << totalDelivered
          << "," << ddr << "," << avgEnergy << "\n";
  summary.close();

  std::string t3324File = outputDir + "/" + stratName + "_seed" + std::to_string(seed) + "_t3324.csv";
  std::ofstream t3324Csv(t3324File);
  if (!t3324Csv.is_open()) {
    std::cerr << "Could not open output file: " << t3324File << std::endl;
    Simulator::Destroy();
    return 1;
  }
  t3324Csv << "time_s,ue,t3324_s\n";
  for (auto &e : g_t3324Log) {
    t3324Csv << e.time_s << "," << e.ue << "," << e.t3324_s << "\n";
  }
  t3324Csv.close();

  std::cout << "[" << stratName << " seed=" << seed << "] "
            << "DDR=" << ddr << " AvgEnergy=" << avgEnergy << "J "
            << "Sent=" << totalSent << " Delivered=" << totalDelivered << std::endl;

  Simulator::Destroy();
  return 0;
}
