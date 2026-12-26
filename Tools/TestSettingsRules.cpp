#include "../Source/Ward/SettingsRules.h"
#include <cassert>
#include <iostream>
#include <string>

int main()
{
    using namespace WardSettings;
    int options[Count] = {};
    ReadOptions("", options);
    for (std::size_t i = 0; i < Count; ++i)
        assert(options[i] == Defaults[i]);

    const std::string old = "0,6,4,0,4,5,3,1,0,1,1,5,1,1,0,";
    ReadOptions(old, options);
    const int legacy[15] = {0,6,4,0,4,5,3,1,0,1,1,5,1,1,0};
    for (std::size_t i = 0; i < 15; ++i)
        assert(options[i] == legacy[i]);
    assert(options[15] == 1);

    ReadOptions(old + "2,", options);
    assert(options[15] == 2 && options[16] == 0 && options[17] == 0);
    ReadOptions(old + "2,2,1,", options);
    assert(options[15] == 2 && options[16] == 2 && options[17] == 1);
    ReadOptions(old + "0,extra,ignored", options);
    assert(options[15] == 0);

    // 5.8の21項目形式は対戦設定と混ぜず、描画6項目だけ末尾へ移す。
    ReadOptions(old + "1,1,3,1,1,1,\r\n", options);
    assert(options[15] == 1 && options[16] == 0 && options[17] == 0);
    assert(options[18] == 1 && options[19] == 1 && options[20] == 3);
    assert(options[21] == 1 && options[22] == 1 && options[23] == 1);
    ReadOptions(old + "0,0,2", options);
    assert(options[15] == 1 && options[18] == 0 && options[20] == 2);
    // 2種類ある18項目形式のうち、曖昧なものは5.9対戦版を優先する。
    ReadOptions(old + "0,1,1,", options);
    assert(options[15] == 0 && options[16] == 1 && options[17] == 1 && options[18] == 2);
    ReadOptions(old + "0,1,1,", options, Layout::LegacyGraphics);
    assert(options[15] == 1 && options[16] == 0 && options[17] == 0);
    assert(options[18] == 0 && options[19] == 1 && options[20] == 1);
    ReadOptions(old + "0,2,1,1,1,2,1,0,1,", options, Layout::Unified);
    assert(options[15] == 0 && options[16] == 2 && options[17] == 1);
    assert(options[18] == 1 && options[19] == 1 && options[20] == 2);
    assert(options[21] == 1 && options[22] == 0 && options[23] == 1);
    // v2の行が途中で切れても旧形式へ誤判定しない。
    ReadOptions(old + "0,2,1,1,1,2,", options, Layout::Unified);
    assert(options[15] == 0 && options[16] == 2 && options[17] == 1);
    assert(options[18] == 1 && options[19] == 1 && options[20] == 2);
    assert(options[21] == 0 && options[22] == 0 && options[23] == 0);
    ReadOptions(old + "1,,2,0,1,999,", options);
    assert(options[18] == 1 && options[19] == 0 && options[20] == 2);
    assert(options[21] == 0 && options[22] == 1 && options[23] == 0);
    for (int difficulty = 0; difficulty < 3; ++difficulty)
        for (int preset = 0; preset < 3; ++preset)
            for (int arena = 0; arena < 2; ++arena)
            {
                const auto gameplay = std::to_string(difficulty) + "," + std::to_string(preset)
                    + "," + std::to_string(arena) + ",";
                ReadOptions(old + gameplay, options);
                assert(options[15] == difficulty && options[16] == preset && options[17] == arena);
                for (std::size_t i = 18; i < Count; ++i) assert(options[i] == Defaults[i]);
            }
    // 描画設定192通りを移行し、対戦側の初期値と独立であることを確認する。
    for (int quality = 0; quality <= 2; ++quality)
        for (int lighting = 0; lighting <= 3; ++lighting)
            for (int toggles = 0; toggles < 16; ++toggles)
            {
                const int values[] = {quality, toggles & 1, lighting, (toggles >> 1) & 1,
                    (toggles >> 2) & 1, (toggles >> 3) & 1};
                std::string graphics;
                for (int value : values) graphics += std::to_string(value) + ",";
                ReadOptions(old + graphics, options);
                for (std::size_t i = 15; i < 18; ++i) assert(options[i] == Defaults[i]);
                for (std::size_t i = 18; i < Count; ++i) assert(options[i] == values[i - 18]);
                ReadOptions(old + "2,1,1," + graphics, options, Layout::Unified);
                assert(options[15] == 2 && options[16] == 1 && options[17] == 1);
                for (std::size_t i = 18; i < Count; ++i) assert(options[i] == values[i - 18]);
            }
    ReadOptions(" 2 , , 3 ,xyz,1.0,-1,99999999999999999,1", options);
    assert(options[0] == 2 && options[1] == Defaults[1] && options[2] == 3);
    assert(options[3] == Defaults[3] && options[4] == Defaults[4] && options[5] == Defaults[5]);
    assert(options[6] == Defaults[6] && options[7] == 1);
    assert(options[15] == 1);

    for (std::size_t i = 0; i < Count; ++i)
    {
        for (int n = 0; n <= Limits[i]; ++n)
            assert(ParseValue(std::to_string(n), i) == n);
        for (auto invalid : {"", "-2", "+2", "1.2", "NaN", "99999999999999999999999", "2x"})
            assert(ParseValue(invalid, i) == Defaults[i]);
        assert(ParseValue(std::to_string(Limits[i] + 1), i) == Defaults[i]);
        assert(ParseValue("0000", i) == 0);
    }
    std::cout << "Legacy and unified settings passed (18 gameplay, 192 graphics combinations and malformed inputs)\n";
}
