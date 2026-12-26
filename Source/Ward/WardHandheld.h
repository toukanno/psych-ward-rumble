#pragma once

#include <climits>
#include <cmath>

namespace WardHandheld
{
// 左は移動用のベクトル長、肩越し視点の右はカメラ用の軸別判定に合わせる。
inline bool StickActive(double LX, double LY, double RX, double RY, bool ShoulderView, double Dead)
{
    return std::sqrt(LX * LX + LY * LY) > Dead ||
           (ShoulderView && (std::abs(RX) > Dead || std::abs(RY) > Dead));
}

// 対戦中の連続したHUD描画間隔を計測する。試合の固定ステップやGPU時間とは独立。
class Meter
{
    static constexpr int MaxMs = 1000;
    int Histogram[MaxMs]{};
    int OverLimit = 0;
    int Frames = 0;
    double Seconds = 0.;
    int PreviousMode = 0;
    double LastSeconds = -1.;
    double WindowSeconds = 0.;
    int WindowFrames = 0;
    double MeanMs = 0.;

    void BreakWindow()
    {
        LastSeconds = -1.;
        WindowSeconds = 0.;
        WindowFrames = 0;
        MeanMs = 0.;
    }

  public:
    void Step(int Mode, double NowSeconds)
    {
        // タイトルに戻ったときと結果画面からの再戦でのみ、試合全体の集計を消す。
        if ((Mode == 0 && PreviousMode != 0) || (Mode == 1 && PreviousMode == 2))
            *this = Meter{};
        PreviousMode = Mode;
        if (Mode != 1 || !std::isfinite(NowSeconds) || NowSeconds < 0.)
        {
            BreakWindow();
            return;
        }

        // 復帰直後の1枚目を新しい基準時刻にする。スリープ等の大幅な時計飛びも区切る。
        const double Elapsed = NowSeconds - LastSeconds;
        if (LastSeconds < 0. || Elapsed < .000001 || Elapsed > 30.)
        {
            BreakWindow();
            LastSeconds = NowSeconds;
            return;
        }
        LastSeconds = NowSeconds;
        WindowSeconds += Elapsed;
        ++WindowFrames;
        if (WindowSeconds >= .5)
        {
            MeanMs = WindowSeconds * 1000. / WindowFrames;
            WindowSeconds = 0.;
            WindowFrames = 0;
        }

        // 練習モードは時間無制限。サンプル数のオーバーフローを防ぐ。
        if (Frames == INT_MAX)
            return;
        ++Frames;
        Seconds += Elapsed;
        // 時計の小数誤差をマイクロ秒に丸めてから、1ms刻みの上端を求める。
        const int Microseconds = static_cast<int>(std::round(Elapsed * 1000000.));
        const int UpperMs = (Microseconds + 999) / 1000;
        if (UpperMs > MaxMs)
            ++OverLimit;
        else
            ++Histogram[UpperMs - 1];
    }

    bool HasRecent() const { return MeanMs > 0.; }
    double RecentFPS() const { return HasRecent() ? 1000. / MeanMs : 0.; }
    double RecentMs() const { return MeanMs; }
    int FrameCount() const { return Frames; }
    double RoundFPS() const { return Frames ? Frames / Seconds : 0.; }
    bool HasP99() const { return Frames >= 100; }
    bool P99Clipped() const { return HasP99() && OverLimit > Frames / 100; }

    double P99Ms() const
    {
        if (!HasP99())
            return 0.;
        // 小さい順の ceil(0.99 * N) 番目。上限を超える場合は表示側で区別する。
        int Rank = Frames - Frames / 100;
        for (int Index = 0; Index < MaxMs; ++Index)
        {
            Rank -= Histogram[Index];
            if (Rank <= 0)
                return Index + 1;
        }
        return MaxMs;
    }
};
}
