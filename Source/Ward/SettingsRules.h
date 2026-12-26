#pragma once

#include <cstddef>
#include <string_view>

namespace WardSettings
{
// 0～14は共通、15～17は対戦、18～23は描画。以降の設定は末尾に追加する。
constexpr std::size_t Count = 24;
constexpr int Limits[Count] = {4,6,4,1,4,5,3,1,1,1,1,5,1,1,0,2,2,1,2,1,3,1,1,1};
constexpr int Defaults[Count] = {4,3,2,1,3,5,1,0,1,0,0,2,0,0,0,1,0,0,2,0,0,0,0,0};

enum class Layout { LegacyAuto, LegacyGraphics, Unified };

constexpr bool IsSpace(char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

inline std::string_view Trim(std::string_view value)
{
    while (!value.empty() && IsSpace(value.front()))
        value.remove_prefix(1);
    while (!value.empty() && IsSpace(value.back()))
        value.remove_suffix(1);
    return value;
}

inline int ParseValue(std::string_view value, std::size_t index)
{
    value = Trim(value);
    if (value.empty())
        return Defaults[index];
    int result = 0;
    for (char c : value)
    {
        if (c < '0' || c > '9')
            return Defaults[index];
        const int digit = c - '0';
        // 範囲外の値は加算前に拒否し、巨大な数値でもオーバーフローさせない。
        if (digit > Limits[index] || result > (Limits[index] - digit) / 10)
            return Defaults[index];
        result = result * 10 + digit;
    }
    return result;
}

inline void ReadOptions(std::string_view csv, int (&options)[Count], Layout layout = Layout::LegacyAuto)
{
    csv = Trim(csv);
    std::string_view fields[Count]{};
    std::size_t length = 0;
    while (!csv.empty() && length < Count)
    {
        const auto next = csv.find(',');
        fields[length++] = csv.substr(0, next);
        if (next == std::string_view::npos) break;
        csv.remove_prefix(next + 1);
    }
    // NightShift-v1.ini は分岐ごとに別の末尾を持つ。旧18項目は照明2/3だけ
    // 自動判別可能。曖昧な場合は対戦側を優先し、明示指定で描画側も復元できる。
    const bool legacyLight = ParseValue(fields[17], 20) >= 2 &&
        (Trim(fields[16]) == "0" || Trim(fields[16]) == "1");
    const bool graphics = layout != Layout::Unified &&
        (length == 21 || (length == 18 && (layout == Layout::LegacyGraphics || legacyLight)));
    for (std::size_t i = 0; i < Count; ++i)
    {
        options[i] = Defaults[i];
        if (graphics && i >= 15 && i < 18) continue;
        const auto source = graphics && i >= 18 ? i - 3 : i;
        if (source < length) options[i] = ParseValue(fields[source], i);
    }
}
}
