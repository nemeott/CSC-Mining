/**
 * @file lifod-link.h
 * @author Wyatt Cliff
 * @brief ns-3 object interface for simulating a LiFOD visible-light link.
 */

#ifndef LIFOD_LINK_H
#define LIFOD_LINK_H

#include <string>
#include <vector>

#include "lifod-experiment.h"
#include "ns3/nstime.h"
#include "ns3/object.h"
#include "ns3/random-variable-stream.h"

namespace ns3 {

/**
 * @brief A point-to-point VLC link whose airtime and errors come from the LiFOD core.
 *
 * ns-3 supplies the event scheduler, simulated time, RNG streams and attribute system.
 * The upstream VLC module supplies the channel metrics; the shared lifod:: sources supply
 * the compression, encoding, decoding and metric calculations within the ns-3 module.
 *
 * Each "window" is trained/compressed (optionally using the previous window), sent for
 * wireSymbols / dataSymbolRate seconds of simulated time, corrupted, decoded and compared.
 * Windows are sent back to back.
 */
class LifodLink : public Object {
   public:
    /// @brief Register the ns-3 attributes and constructor for this object type.
    static TypeId GetTypeId();
    /// @brief Create a link and initialize its random-variable stream.
    LifodLink();
    /// @brief Destroy the link.
    ~LifodLink() override;

    /// @brief Accumulated measurements for all windows delivered by the link.
    struct Stats {
        /// @brief Number of windows delivered.
        uint64_t windows = 0;
        /// @brief Total number of original data bits.
        uint64_t origBits = 0;
        /// @brief Total transmitted symbols, including estimated preambles.
        uint64_t wireSymbols = 0;
        /// @brief Total positional bit errors after decoding.
        uint64_t bitErrors = 0;
        /// @brief Sum of measured mining durations in seconds.
        double miningSecondsTotal = 0;
        /// @brief Maximum estimated working-set size in bytes.
        uint64_t memBytesMax = 0;
        /// @brief Sum of selected input-symbol widths or greedy CSC lengths.
        double symbolWidthSum = 0;
        /// @brief Sum of codebook or CSC-set entry counts.
        double codebookEntrySum = 0;
        /// @brief SNR estimate for the most recently delivered window.
        double snrDb = 0;
        /// @brief Simulated time at delivery of the most recent window, in seconds.
        double elapsedS = 0;
    };

    /// @brief Set the ordered bit windows to transmit.
    void SetWindows(std::vector<lifod::Bits> windows);
    /// @brief Validate configuration and schedule the first window before Simulator::Run().
    void Start();

    /// @brief Return accumulated link statistics.
    [[nodiscard]] const Stats& GetStats() const { return m_stats; }
    /// @brief Return original bits delivered per simulated second.
    [[nodiscard]] double ThroughputBps() const;
    /// @brief Return the measured positional bit error rate.
    [[nodiscard]] double Ber() const;
    /// @brief Return correctly decoded bits per simulated second.
    [[nodiscard]] double GoodputBps() const;

    /// @brief Return the CSV column names for CsvRow().
    static std::string CsvHeader();
    /// @brief Format the current aggregate statistics as one CSV row.
    [[nodiscard]] std::string CsvRow() const;

   private:
    /// @brief Process and schedule delivery of the next window, if any remain.
    void ProcessNext();
    /// @brief Accumulate a completed window and schedule the following one.
    void Delivered(lifod::WindowResult r);

    /// @brief Selected compression method name.
    std::string m_method{"proposed"};
    /// @brief Transmitter-receiver separation in metres.
    double m_distance{3.0};
    /// @brief Target dimming level.
    double m_dimming{0.5};
    /// @brief Raw OOK symbol rate before dimming overhead, in symbols per second.
    double m_symbolRate{400e3};
    /// @brief Maximum greedy CSC pattern length in bits.
    uint32_t m_maxLen{6};
    /// @brief Maximum proposed Huffman input-symbol width in bits.
    uint32_t m_maxSymbolWidth{6};
    /// @brief Maximum number of compensation symbol codes.
    uint32_t m_maxCscs{lifod::kHardMaxCscs};
    /// @brief Resynchronization frame size in original bits; zero means one window per frame.
    uint32_t m_frameBits{0};
    /// @brief Minimum fraction of the original input bits that a mining round must save.
    double m_minBonusRatio{0.10};
    /// @brief Multiplier applied to the literal-bit error probability for CSC symbols.
    double m_csErrMult{1.0};
    /// @brief SNR threshold for allowing six-bit Huffman input symbols.
    double m_snrHighDb{12.0};
    /// @brief SNR threshold for allowing four-bit Huffman input symbols.
    double m_snrMidDb{8.0};
    /// @brief Mining-time budget used to cap Huffman input-symbol width, in milliseconds.
    double m_miningBudgetMs{1e9};
    /// @brief Whether each window is trained on the preceding window.
    bool m_trainOnPrevious{true};
    /// @brief Whether to use the first window only as training data.
    bool m_skipFirstWindow{false};
    /// @brief Simulated delay per wall-clock mining second; zero means no compute delay.
    double m_miningTimeScale{0.0};

    /// @brief Core experiment configuration assembled from the ns-3 attributes.
    lifod::ExperimentConfig m_cfg;
    /// @brief Input windows in transmission order.
    std::vector<lifod::Bits> m_windows;
    /// @brief Index of the next window to process.
    size_t m_next{0};
    /// @brief Random stream used to model channel bit errors.
    Ptr<UniformRandomVariable> m_rng;
    /// @brief Aggregate results for delivered windows.
    Stats m_stats;
};

} // namespace ns3

#endif
