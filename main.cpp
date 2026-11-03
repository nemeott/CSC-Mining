#include <chrono>
#include <fstream>
#include <iostream>

#include "csc_miner.h"

int main() {
    std::ifstream bit_stream("bit_stream_test.txt");
    std::string bits;
    while (std::getline(bit_stream, bits)) {
        while (!bits.empty() && bits.back() == '\r') {
            bits.pop_back();
        }

        const auto now = std::chrono::steady_clock::now();
        const auto results = csc::mine_naive(bits);
        const auto time_taken_us =
            std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - now).count();
        std::cout << bits.size() << " bits, " << results.size() << " CSCs, " << time_taken_us << " us\n";

        for (const auto& result : results) {
            std::cout << "  " << result.pattern << " bonus=" << result.bonus << " ratio=" << result.ratio << "\n";
        }
    }
}
