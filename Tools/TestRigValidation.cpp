#include "../Source/Ward/RigValidation.h"
#include <cassert>
#include <limits>
#include <iostream>

int main()
{
    using namespace WardRigValidation;
    const float Nan = std::numeric_limits<float>::quiet_NaN();
    const float Inf = std::numeric_limits<float>::infinity();
    const float Good[7] = {0, 0, 0, 0, 0, 0, 1};
    const float NoRotation[7] = {0, 0, 0, 0, 0, 0, 0};
    const float Broken[7] = {Nan, 0, 0, 0, 0, 0, 1};
    assert(ValidTransform(Good) && !ValidTransform(NoRotation) && !ValidTransform(Broken));
    assert(ValidInfluence(0, 3, 0) && ValidInfluence(2, 3, 1));
    assert(!ValidInfluence(-1, 3, .5f) && !ValidInfluence(3, 3, .5f));
    assert(!ValidInfluence(1, 3, Nan) && !ValidInfluence(1, 3, Inf));
    assert(!ValidInfluence(1, 3, -0.1f) && !ValidInfluence(1, 3, 1.1f));
    assert(FreshCapture(0) && FreshCapture(.749) && FreshCapture(-.05));
    assert(!FreshCapture(.75) && !FreshCapture(-1) && !FreshCapture(Nan));
    float values[21] = {};
    for (int i = 0; i < 21; ++i) values[i] = float(i) * .01f;
    assert(ApplySpeech(values, .56f) && values[0] == .56f);
    assert(values[10] == values[20] && std::abs(values[10]-.1456f) < 1.e-6f);
    assert(!ApplySpeech(values, -.01f) && !ApplySpeech(values, .57f));
    assert(!ApplySpeech(values, Nan) && !ApplySpeech(values, Inf) && values[0] == .56f);
    assert(ApplySpeech(values, 0.f));
    for (int i = 0; i < 21; ++i) assert(values[i] == (i%10 ? float(i)*.01f : 0.f));
    assert(Normalizable(.8) && Normalizable(1) && !Normalizable(0));
    assert(!Normalizable(Inf) && !Normalizable(65));
    double a=.3,b=.6;
    assert(std::abs(a/(a+b)+b/(a+b)-1)<1e-12);
    std::cout << "Rig validation passed: all checks\n";
}
