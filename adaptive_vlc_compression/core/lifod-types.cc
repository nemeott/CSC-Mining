/**
 * @file lifod-types.cc
 * @author Wyatt Cliff
 * @brief Implementations for shared LiFOD bitstream utilities and types.
 */

#include "lifod-types.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <utility>

namespace lifod
{

bool
Csc::operator==(const Csc& other) const
{
    return len == other.len && value == other.value;
}

namespace
{

int
HexNibble(char ch)
{
    if (ch >= '0' && ch <= '9')
    {
        return ch - '0';
    }
    if (ch >= 'a' && ch <= 'f')
    {
        return ch - 'a' + 10;
    }
    if (ch >= 'A' && ch <= 'F')
    {
        return ch - 'A' + 10;
    }
    return -1;
}

} // namespace

Bits
BytesToBits(const std::vector<uint8_t>& bytes)
{
    Bits out;
    out.reserve(bytes.size() * 8);
    for (uint8_t by : bytes)
    {
        for (int k = 7; k >= 0; --k)
        {
            out.push_back((by >> k) & 1);
        }
    }
    return out;
}

bool
LoadBitsFile(const std::string& path, Bits& out)
{
    // Text files accept either a continuous bit string or hexadecimal bytes; raw files are bytes.
    const bool textBits = std::filesystem::path(path).extension() == ".txt";
    std::ifstream f(path, textBits ? std::ios::in : std::ios::in | std::ios::binary);
    if (!f)
    {
        return false;
    }
    if (textBits)
    {
        std::vector<std::string> tokens;
        std::string token;
        bool hexadecimal = false;
        while (f >> token)
        {
            if (token.rfind("0x", 0) == 0 || token.rfind("0X", 0) == 0)
            {
                hexadecimal = true;
                token.erase(0, 2);
                if (token.empty())
                {
                    return false;
                }
            }
            for (unsigned char ch : token)
            {
                if ((ch >= '2' && ch <= '9') || (ch >= 'a' && ch <= 'f') ||
                    (ch >= 'A' && ch <= 'F'))
                {
                    hexadecimal = true;
                }
            }
            tokens.push_back(std::move(token));
        }

        // Any hexadecimal marker or digit selects hex parsing for the entire text file.
        Bits bits;
        if (!hexadecimal)
        {
            for (const std::string& part : tokens)
            {
                for (char ch : part)
                {
                    if (ch != '0' && ch != '1')
                    {
                        return false;
                    }
                    bits.push_back(static_cast<uint8_t>(ch - '0'));
                }
            }
        }
        else
        {
            std::vector<uint8_t> bytes;
            if (tokens.size() == 1)
            {
                // A single odd-length hex token is interpreted with a leading half-byte.
                const std::string& hex = tokens.front();
                size_t pos = 0;
                if (hex.size() % 2 != 0)
                {
                    const int nibble = HexNibble(hex.front());
                    if (nibble < 0)
                    {
                        return false;
                    }
                    bytes.push_back(static_cast<uint8_t>(nibble));
                    pos = 1;
                }
                for (; pos < hex.size(); pos += 2)
                {
                    unsigned byte = 0;
                    for (size_t digit = pos; digit < pos + 2; ++digit)
                    {
                        const int nibble = HexNibble(hex[digit]);
                        if (nibble < 0)
                        {
                            return false;
                        }
                        byte = (byte << 4) | nibble;
                    }
                    bytes.push_back(static_cast<uint8_t>(byte));
                }
            }
            else
            {
                for (const std::string& part : tokens)
                {
                    if (part.empty() || part.size() > 2)
                    {
                        return false;
                    }
                    unsigned byte = 0;
                    for (char ch : part)
                    {
                        const int nibble = HexNibble(ch);
                        if (nibble < 0)
                        {
                            return false;
                        }
                        byte = (byte << 4) | nibble;
                    }
                    bytes.push_back(static_cast<uint8_t>(byte));
                }
            }
            bits = BytesToBits(bytes);
        }
        out = std::move(bits);
        return true;
    }

    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    out = BytesToBits(bytes);
    return true;
}

std::vector<std::string>
ListBitsFiles(const std::string& dir)
{
    namespace fs = std::filesystem;
    std::vector<std::string> files;
    std::error_code ec;
    if (!fs::exists(dir, ec))
    {
        return files;
    }
    for (const auto& e : fs::directory_iterator(dir, ec))
    {
        if (e.is_regular_file() &&
            (e.path().extension() == ".bits" || e.path().extension() == ".txt"))
        {
            files.push_back(e.path().string());
        }
    }
    std::sort(files.begin(), files.end());
    return files;
}

} // namespace lifod
