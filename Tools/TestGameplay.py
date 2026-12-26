"""Run the combat, clock, scoring, replay and route fixtures from QA.inl with C++17 stubs."""
import re
import unittest

from WardNative import SOURCE, check_cases

# エンジン固有の入力・メッシュ・リグの検証は実機の WardTest に残す。
ENGINE_ONLY = {"KeySettingsRestore", "Elbows", "Knees", "CorrectiveDelta", "NeckRim"}


def extract(source, begin, end):
    start = source.index(begin)
    return source[start:source.index(end, start)] + "\n"


def gameplay_unit():
    header, game, bays, qa = [
        (SOURCE / name).read_text(encoding="utf8")
        for name in ("WardMode.h", "WardMode.cpp", "Bays.inl", "QA.inl")
    ]
    # 対戦データ・関数宣言は現行ヘッダーから取得する。UI と描画部品の生成だけを除く。
    declarations = (
        '#include "GameplayStub.h"\n'
        + extract(header, "struct FContender", "UCLASS()")
        + "struct AWardHUD : AHUD {\n"
        + extract(header, "FContender People[6];", "AActor *Root();")
        + extract(header, "void Make(", "void DrawVisualQA();")
        + extract(header, "void BeginRound(", "void Show();")
        + "    void RecordMoment(){}\n"
        + "};\n"
    )
    # Make のモデル作成、FinishRound のファイル出力を外し、チーム割当と試合終了を使う。
    logic = (
        extract(game, "void AWardHUD::Make(", "auto A = F.Body;")
        + extract(game, "int Cast[4]", "if (Series)")
        + "}\n"
        + '#include "WardCargo.inl"\n'
        + "void AWardHUD::PoseQuilt(FContender&){}\n"
        + "void AWardHUD::ResetMoments(){}\n"
        + "void AWardHUD::MarkMoment(WardMoment::Kind,V){}\n"
        + bays[:bays.index("void AWardHUD::BuildBays()")]
        + bays[bays.index("bool AWardHUD::Private"):]
        + extract(game, "void AWardHUD::Award(", "if (Test || RoundSaved)")
        + "}\n"
        + extract(game, "V AWardHUD::SafeSpawn(", "void AWardHUD::Show()")
    )
    comedy = (SOURCE / "ComedyQA.inl").read_text(encoding="utf8")
    logic += extract(comedy, "bool AWardHUD::StageComedy(", "void AWardHUD::DrawComedyQA()")
    # ゲーム内の QA と同じ初期化、操作、判定を実行する。アサーションの欠落も失敗にする。
    after_elbows = qa[qa.index('Check(TEXT("Elbows")'):]
    assertions = (
        extract(qa, "auto Fresh=", "FFileHelper::SaveStringToFile(FirstTrace")
        + extract(after_elbows, "Fresh(0);", "bool KneeBends=")
        + extract(qa, 'Check(TEXT("MatchLabel")', "bool MorphOK=")
    )
    expected = set(re.findall(r'Check\(TEXT\("([^"]+)"\)', qa)) - ENGINE_ONLY
    expected.update(f"UniqueSlotRole{n}" for n in range(3))
    program = declarations + logic + r'''
void AWardHUD::RecordQA()
{
    Test=true;
    Lead=3;
    Lounge=Root();
    Curtain=Root();
    WardSettings::ReadOptions("",Options);
    auto Check=[](const char* key,bool passed){std::cout<<key<<"="<<int(passed)<<"\n";};
''' + assertions + r'''
}
int main()
{
    AWardHUD hud{};
    hud.RecordQA();
    for (int scene=0; scene<6; ++scene)
        std::cout<<"StageComedy"<<scene<<"="<<int(hud.StageComedy(scene))<<"\n";
}
'''
    return program, expected


class Gameplay(unittest.TestCase):
    def test_wardtest_logic(self):
        unit, expected = gameplay_unit()
        self.assertTrue({"AimReplace", "AllyShot", "ReplayTrace", "FinalFrame", "SlowClock"} <= expected)
        check_cases(self, unit, expected | {f"StageComedy{i}" for i in range(6)})
        print(f"{len(expected)} offline WardTest scenarios and 6 scene setups passed (actor and math stubs).")


if __name__ == "__main__":
    unittest.main()
