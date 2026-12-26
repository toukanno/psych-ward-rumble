"""Compile the game geometry and corresponding QA scenarios with standalone C++17 math."""
import unittest

from WardNative import SOURCE, check_cases
EXPECTED = {
    "DoorBoundary", "RoundTrips", "RoomTransfer", "BehindBed", "RetargetRoom",
    "BedCorners", "LockerCorners", "DoorGap", "WallSlide", "WindowLimit", "SeatLimit",
    "FriendlyPush", "Passing", "KOBodyWall", "CameraHide", "CameraRecover", "LoungeCollision",
    "SpawnLanes", "LoungeCamera", "DoorImpact",
}


def unit():
    # 製品版の判定とQAの式を複製せず取り込む。範囲が変われば、黙って省略せずに失敗する。
    bays = (SOURCE / "Bays.inl").read_text(encoding="utf8")
    qa = (SOURCE / "QA.inl").read_text(encoding="utf8")

    def fixture(begin, key):
        first = qa.index(begin)
        last = qa.index(";", qa.index(f'Check(TEXT("{key}")', first))
        return qa[first:last + 1] + "\n"

    tests = "".join([
        fixture("bool Rooms=true", "DoorBoundary"),
        fixture("auto Travel=", "FriendlyPush"),
        fixture("bool Passing=true", "Passing"),
        fixture("bool ClearBodies=true", "CameraRecover"),
        fixture("RoundArena=1;", "LoungeCollision"),
    ])
    return ('#define WARD_BAY_ONLY\n#include "BayMathStub.h"\n' + bays[:bays.index("void AWardHUD::BuildBays()")] + r'''
#define TEXT(S) S
bool AWardHUD::Test()
{
    bool Good=true;
    auto Check=[&](const char *Label,bool Passed){
        std::cout<<Label<<"="<<int(Passed)<<"\n";
        Good &= Passed;
    };
''' + tests + r'''
    // 同じカメラと飛翔物の判定が、家具・壁の手前で止まることを別途検査。
    bool Lanes=true, Clear=true;
    for (int Arena=0;Arena<=1;++Arena)
    {
        RoundArena=Arena;
        for (int K=0;K<6;++K) Lanes &= !WallHit(SpawnLane(K,K>=3),29);
        for (int Side : {-1,1})
        {
            const V Player(165.*Side,0,0);
            float Length=1;
            const V Eye=BehindPlayer(Player,R(0,Side>0?180.:0.,0),1,.016f,Length);
            Clear &= !WallHit(Eye,16) && (Arena==1 ? Length<1.f : Length==1.f);
        }
    }
    Check("SpawnLanes",Lanes);
    Check("LoungeCamera",Clear);
    const float Hit=WallFraction(V(155,655,114),V(155,835,114),14);
    Check("DoorImpact",std::abs(655.+180.*Hit-703.)<.05);
    return Good;
}
int main()
{
    AWardHUD Hud;
    return Hud.Test()?0:1;
}
''')


class BayGeometry(unittest.TestCase):
    def test_runtime_helpers(self):
        check_cases(self, unit(), EXPECTED)
        print(f"{len(EXPECTED)} offline geometry scenarios passed (C++ math stubs).")


if __name__ == "__main__":
    unittest.main()
