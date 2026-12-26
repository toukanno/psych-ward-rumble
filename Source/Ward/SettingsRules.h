#pragma once

#include <cstddef>
#include <string_view>

namespace WardSettings
{
// Append-only order: the old 15-entry format has no CPU difficulty field.
constexpr std::size_t Count = 18;
constexpr int Limits[Count] = {4,6,4,1,4,5,3,1,1,1,1,5,1,1,0,2,2,1};
constexpr int Defaults[Count] = {4,3,2,1,3,5,1,0,1,0,0,2,0,0,0,1,0,0};

constexpr bool IsSpace(char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

inline int ParseValue(std::string_view value, std::size_t index)
{
    while (!value.empty() && IsSpace(value.front()))
        value.remove_prefix(1);
    while (!value.empty() && IsSpace(value.back()))
        value.remove_suffix(1);
    if (value.empty())
        return Defaults[index];
    int result = 0;
    for (char c : value)
    {
        if (c < '0' || c > '9')
            return Defaults[index];
        const int digit = c - '0';
        // Validate before arithmetic; malformed large integers cannot overflow.
        if (digit > Limits[index] || result > (Limits[index] - digit) / 10)
            return Defaults[index];
        result = result * 10 + digit;
    }
    return result;
}

inline void ReadOptions(std::string_view csv, int (&options)[Count])
{
    for (std::size_t i = 0; i < Count; ++i)
    {
        const auto next = csv.find(',');
        options[i] = ParseValue(csv.substr(0, next), i);
        if (next == std::string_view::npos)
            csv = {};
        else
            csv.remove_prefix(next + 1);
    }
}
}
