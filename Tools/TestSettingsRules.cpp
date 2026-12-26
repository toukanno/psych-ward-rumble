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
    std::cout << "Legacy and malformed settings checks passed\n";
}
