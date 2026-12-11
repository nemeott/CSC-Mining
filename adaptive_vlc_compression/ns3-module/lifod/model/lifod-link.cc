/**
 * @file lifod-link.cc
 * @author Wyatt Cliff
 * @brief ns-3 attribute registration and event-driven LiFOD link behavior.
 */

#include "lifod-link.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <sstream>

#include "ns3/abort.h"
#include "ns3/boolean.h"
#include "ns3/double.h"
#include "ns3/log.h"
#include "ns3/node.h"
#include "ns3/simulator.h"
#include "ns3/string.h"
#include "ns3/uinteger.h"
#include "ns3/vlcChannelHelper.h"
#include "ns3/vlcDeviceHelper.h"

namespace ns3 {

NS_LOG_COMPONENT_DEFINE("LifodLink");
NS_OBJECT_ENSURE_REGISTERED(LifodLink);

namespace {

struct VlcChannelMetrics {
    double snrDb;
    double ber;
};

VlcChannelMetrics CalculateVlcChannelMetrics(double distance, double dimming, uint32_t modulationScheme) {
    const std::string transmitter = "lifod-tx";
    const std::string receiver = "lifod-rx";
    const std::string channel = "lifod-channel";

    Ptr<vlc::vlc_DeviceHelper> devices = CreateObject<vlc::vlc_DeviceHelper>();
    devices->CreateTransmitter(transmitter);
    devices->SetTXSignal(transmitter, 1000, dimming, 0.2e-3, 4.5e-3, 0.5e-3);
    devices->SetTrasmitterParameter(transmitter, "Bias", 0.5e-3);
    devices->SetTrasmitterBoost(transmitter);
    devices->SetTrasmitterParameter(transmitter, "SemiAngle", 60);
    devices->SetTrasmitterParameter(transmitter, "Azimuth", 0);
    devices->SetTrasmitterParameter(transmitter, "Elevation", 180);
    devices->SetTrasmitterPosition(transmitter, 0, 0, distance);
    devices->SetTrasmitterParameter(transmitter, "Gain", 70);
    devices->SetTrasmitterParameter(transmitter, "DataRateInMBPS", 5);

    devices->CreateReceiver(receiver);
    devices->SetReceiverParameter(receiver, "FilterGain", 1);
    devices->SetReceiverParameter(receiver, "RefractiveIndex", 1.5);
    devices->SetReceiverParameter(receiver, "FOVAngle", 60);
    devices->SetReceiverParameter(receiver, "ConcentrationGain", 0);
    devices->SetReceiverParameter(receiver, "PhotoDetectorArea", 1.0e-4);
    devices->SetReceiverParameter(receiver, "RXGain", 0);
    devices->SetReceiverParameter(receiver, "DutyCycle", dimming);
    devices->SetReceiverParameter(receiver, "Beta", 1);
    devices->SetReceiverParameter(receiver, "SetModulationScheme", modulationScheme);
    devices->SetReceiverPosition(receiver, 0, 0, 0);

    vlc::vlcChannelHelper channelHelper;
    channelHelper.CreateChannel(channel);
    channelHelper.SetPropagationLoss(channel, "VLCPropagationLoss");
    channelHelper.SetPropagationDelay(channel, 2);
    channelHelper.AttachTransmitter(channel, transmitter, devices);
    channelHelper.AttachReceiver(channel, receiver, devices);
    channelHelper.SetChannelParameter(channel, "TEMP", 295);
    channelHelper.SetChannelParameter(channel, "ElectricNoiseBandWidth", 5 * 1.0e6);
    channelHelper.SetChannelWavelength(channel, 380, 780);
    Ptr<Node> txNode = CreateObject<Node>();
    Ptr<Node> rxNode = CreateObject<Node>();
    channelHelper.Install(channel, txNode, rxNode);

    const double snr = channelHelper.GetChannelSNR(channel);
    const double ber = devices->GetReceiverParameter(receiver, "BER");
    NS_ABORT_MSG_IF(!std::isfinite(snr) || snr <= 0, "Aldalbahias/VLC returned invalid SNR " << snr);
    NS_ABORT_MSG_IF(!std::isfinite(ber) || ber < 0 || ber > 1, "Aldalbahias/VLC returned invalid BER " << ber);
    return {10.0 * std::log10(snr), ber};
}

} // namespace

TypeId LifodLink::GetTypeId() {
    // Expose simulation parameters through ns-3's attribute system with input validation.
    static TypeId tid =
        TypeId("ns3::LifodLink")
            .SetParent<Object>()
            .SetGroupName("Lifod")
            .AddConstructor<LifodLink>()
            // clang-format off
            .AddAttribute("Method",
                          "ook | vppm | greedy | optimal | proposed",
                          StringValue("proposed"),
                          MakeStringAccessor(&LifodLink::m_method),
                          MakeStringChecker())
            .AddAttribute("Distance",
                          "LED-to-photodiode distance (m)",
                          DoubleValue(3.0),
                          MakeDoubleAccessor(&LifodLink::m_distance),
                          MakeDoubleChecker<double>(0.01))
            .AddAttribute("Dimming",
                          "Dimming level in (0,1]",
                          DoubleValue(0.5),
                          MakeDoubleAccessor(&LifodLink::m_dimming),
                          MakeDoubleChecker<double>(0.01, 1.0))
            .AddAttribute("SymbolRate",
                          "Raw OOK symbol rate (symbols/s)",
                          DoubleValue(400e3),
                          MakeDoubleAccessor(&LifodLink::m_symbolRate),
                          MakeDoubleChecker<double>(1.0))
            .AddAttribute("MaxLen",
                          "Longest greedy CSC pattern in bits (2..6)",
                          UintegerValue(6),
                          MakeUintegerAccessor(&LifodLink::m_maxLen),
                          MakeUintegerChecker<uint32_t>(2, 6))
            .AddAttribute("MaxSymbolWidth",
                          "Maximum proposed Huffman input-symbol width (2..6; adaptive widths are 2/4/6)",
                          UintegerValue(6),
                          MakeUintegerAccessor(&LifodLink::m_maxSymbolWidth),
                          MakeUintegerChecker<uint32_t>(2, 6))
            .AddAttribute("MaxCscs",
                          "Maximum CSC set size (124 includes every pattern of length 2..6)",
                          UintegerValue(lifod::kHardMaxCscs),
                          MakeUintegerAccessor(&LifodLink::m_maxCscs),
                          MakeUintegerChecker<uint32_t>(1, lifod::kHardMaxCscs))
            .AddAttribute("FrameBits",
                          "Resync granularity in original bits (0 = whole window is one frame)",
                          UintegerValue(0),
                          MakeUintegerAccessor(&LifodLink::m_frameBits),
                          MakeUintegerChecker<uint32_t>())
            .AddAttribute("MinBonusRatio",
                          "Stop mining when a round saves less than this fraction of original input bits",
                          DoubleValue(0.10),
                          MakeDoubleAccessor(&LifodLink::m_minBonusRatio),
                          MakeDoubleChecker<double>(0.0, 1.0))
            .AddAttribute("CsErrorMultiplier",
                          "CSC symbol error probability = min(0.5, this * literal-bit error probability)",
                          DoubleValue(1.0),
                          MakeDoubleAccessor(&LifodLink::m_csErrMult),
                          MakeDoubleChecker<double>(0.0))
            .AddAttribute("SnrHighDb",
                          "Proposed mode: SNR (dB) at or above which 6-bit input symbols are allowed",
                          DoubleValue(12.0),
                          MakeDoubleAccessor(&LifodLink::m_snrHighDb),
                          MakeDoubleChecker<double>())
            .AddAttribute("SnrMidDb",
                          "Proposed mode: SNR (dB) at or above which 4-bit input symbols are allowed",
                          DoubleValue(8.0),
                          MakeDoubleAccessor(&LifodLink::m_snrMidDb),
                          MakeDoubleChecker<double>())
            .AddAttribute("MiningBudgetMs",
                          "Device codebook-build budget (ms); caps the Huffman input-symbol width",
                          DoubleValue(1e9),
                          MakeDoubleAccessor(&LifodLink::m_miningBudgetMs),
                          MakeDoubleChecker<double>(0.0))
            .AddAttribute("TrainOnPrevious",
                          "Mine on the previous window (true, realistic) or the current one (false)",
                          BooleanValue(true),
                          MakeBooleanAccessor(&LifodLink::m_trainOnPrevious),
                          MakeBooleanChecker())
            .AddAttribute("SkipFirstWindow",
                          "Use the first window only as training data",
                          BooleanValue(false),
                          MakeBooleanAccessor(&LifodLink::m_skipFirstWindow),
                          MakeBooleanChecker())
            .AddAttribute("MiningTimeScale",
                          "Simulated compute delay = measured mining seconds * this (0 = free)",
                          DoubleValue(0.0),
                          MakeDoubleAccessor(&LifodLink::m_miningTimeScale),
                          MakeDoubleChecker<double>(0.0));
    // clang-format on
    return tid;
}

LifodLink::LifodLink() { m_rng = CreateObject<UniformRandomVariable>(); }

LifodLink::~LifodLink() = default;

void LifodLink::SetWindows(std::vector<lifod::Bits> windows) { m_windows = std::move(windows); }

void LifodLink::Start() {
    // Translate ns-3 attributes to the shared experiment configuration before scheduling events.
    lifod::Method method;
    NS_ABORT_MSG_UNLESS(lifod::ParseMethod(m_method, method),
                        "Unknown Method '" << m_method << "' (ook|vppm|greedy|optimal|proposed)");
    NS_ABORT_MSG_IF(m_windows.empty(), "LifodLink::SetWindows() was not called or is empty");

    m_cfg = lifod::ExperimentConfig();
    m_cfg.method = method;
    m_cfg.miner.maxLen = static_cast<uint8_t>(m_maxLen);
    m_cfg.maxSymbolWidth = static_cast<uint8_t>(m_maxSymbolWidth);
    m_cfg.miner.maxCscs = m_maxCscs;
    m_cfg.frameBits = m_frameBits;
    m_cfg.miner.minBonusRatio = m_minBonusRatio;
    m_cfg.dimming = m_dimming;
    m_cfg.csErrMult = m_csErrMult;
    m_cfg.thresholds.snrHighDb = m_snrHighDb;
    m_cfg.thresholds.snrMidDb = m_snrMidDb;
    m_cfg.device.miningBudgetMs = m_miningBudgetMs;
    const uint32_t modulationScheme = (m_method == "vppm") ? 2 : 0;
    const VlcChannelMetrics channelMetrics =
        CalculateVlcChannelMetrics(m_distance, m_dimming, modulationScheme);
    m_cfg.channelSnrDb = channelMetrics.snrDb;
    m_cfg.channelBer = channelMetrics.ber;

    m_next = m_skipFirstWindow ? 1 : 0;
    m_stats = Stats();
    Simulator::ScheduleNow(&LifodLink::ProcessNext, this);
}

void LifodLink::ProcessNext() {
    if (m_next >= m_windows.size()) {
        return;
    }
    static const lifod::Bits kEmpty;
    const lifod::Bits& data = m_windows[m_next];
    const lifod::Bits& train = m_trainOnPrevious ? (m_next > 0 ? m_windows[m_next - 1] : kEmpty) : data;

    auto uniform = [this]() { return m_rng->GetValue(); };
    lifod::WindowResult r = lifod::ProcessWindow(m_cfg, train, data, uniform);

    // Simulated service time combines optional compute delay and transmission airtime.
    const double dataSymbolRate =
        lifod::ModulationSymbolRate(m_method, m_symbolRate, m_dimming);
    const Time compute = Seconds(r.miningSeconds * m_miningTimeScale);
    const Time airtime = Seconds(static_cast<double>(r.wireSymbols) / dataSymbolRate);

    ++m_next;
    Simulator::Schedule(compute + airtime, &LifodLink::Delivered, this, r);
}

void LifodLink::Delivered(lifod::WindowResult r) {
    // Update statistics only when the scheduled transmission has completed.
    ++m_stats.windows;
    m_stats.origBits += r.origBits;
    m_stats.wireSymbols += r.wireSymbols;
    m_stats.bitErrors += r.bitErrors;
    m_stats.miningSecondsTotal += r.miningSeconds;
    m_stats.memBytesMax = std::max<uint64_t>(m_stats.memBytesMax, r.workingSetBytes);
    m_stats.symbolWidthSum += r.maxLenUsed;
    m_stats.codebookEntrySum += static_cast<double>(r.codebookEntries);
    m_stats.snrDb = r.snrDb;
    m_stats.elapsedS = Simulator::Now().GetSeconds();
    Simulator::ScheduleNow(&LifodLink::ProcessNext, this);
}

double LifodLink::ThroughputBps() const {
    return m_stats.elapsedS > 0 ? static_cast<double>(m_stats.origBits) / m_stats.elapsedS : 0.0;
}

double LifodLink::GoodputBps() const {
    return m_stats.elapsedS > 0
               ? static_cast<double>(m_stats.origBits - std::min(m_stats.origBits, m_stats.bitErrors)) /
                     m_stats.elapsedS
               : 0.0;
}

double LifodLink::Ber() const {
    return m_stats.origBits ? static_cast<double>(m_stats.bitErrors) / m_stats.origBits : 0.0;
}

std::string LifodLink::CsvHeader() {
    return "method,distance_m,dimming,windows,orig_bits,wire_symbols,sim_time_s,"
           "throughput_bps,goodput_bps,ber,mining_ms_mean,mem_bytes_max,avg_symbol_width,"
           "avg_codebook_entries,snr_db";
}

std::string LifodLink::CsvRow() const {
    const double w = std::max<uint64_t>(m_stats.windows, 1);
    std::ostringstream os;
    os << m_method << "," << m_distance << "," << m_dimming << "," << m_stats.windows << "," << m_stats.origBits << ","
       << m_stats.wireSymbols << "," << m_stats.elapsedS << "," << ThroughputBps() << "," << GoodputBps() << ","
       << Ber() << "," << 1000.0 * m_stats.miningSecondsTotal / w << "," << m_stats.memBytesMax << ","
       << m_stats.symbolWidthSum / w << "," << m_stats.codebookEntrySum / w << "," << m_stats.snrDb;
    return os.str();
}

} // namespace ns3
