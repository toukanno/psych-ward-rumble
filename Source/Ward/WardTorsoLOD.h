#pragma once
#include <cmath>
#include <cstddef>

namespace WardTorsoLOD
{
// 離れる側と近づく側の閾値に差を持たせ、境界付近での再生成を避ける。
inline bool UseFar(double distanceSquared, int quality, bool wasFar, bool eligible)
{
    if (!eligible || !std::isfinite(distanceSquared)) return false;
    const double enter = quality == 0 ? 800. : quality == 1 ? 1050. : 1350.;
    const double threshold = wasFar ? enter - 160. : enter;
    return distanceSquared >= threshold*threshold;
}

constexpr int Columns = 25;
constexpr int Stride = Columns + 1;
constexpr int MaxRows = 256;

inline bool CanSkip(const int *previous, const int *middle, const int *next)
{
    // 首、肩、裾は元の輪郭を保持。前後どちらのUVでも輪郭のずれは最大1画素。
    if (previous[2] < 340 || next[2] > 600 ||
        middle[2] - previous[2] != 5 || next[2] - middle[2] != 5)
        return false;
    for (int i = 3; i <= 6; ++i)
        if (std::abs(previous[i] + next[i] - 2*middle[i]) > 2)
            return false;
    return true;
}

// 元の頂点配列は並べ替えず、胴体の連続する2区間だけを1区間にまとめる。
// 正面・背面共通の行を間引き、側面境界にT字接続や亀裂を作らない。
template<std::size_t N, typename Emit>
bool BuildFar(const int (&anatomy)[N][7], int job, int vertexCount, int indexCount, Emit emit)
{
    const int *rows[MaxRows]{};
    int count = 0;
    for (const auto &r : anatomy)
    {
        if (r[0] != job || r[1] != 0 || r[2] < 200 || r[2] > 800) continue;
        if (count == MaxRows || (count && rows[count-1][2] >= r[2])) return false;
        rows[count++] = r;
    }
    // 首側は開いた50辺、裾側には中央頂点が1つ。仕様変更時は元のメッシュに戻す。
    if (count < 3 || rows[0][2] != 200 || vertexCount != count*Stride + 1 ||
        indexCount != (count - 1)*Columns*6 + Columns*3) return false;
    bool reduced = false;
    for (int first = 0; first < count - 1;)
    {
        int last = first + 1;
        if (last + 1 < count && CanSkip(rows[first], rows[last], rows[last + 1]))
        {
            ++last;
            reduced = true;
        }
        for (int col = 0; col < Columns; ++col)
        {
            const int a = first*Stride + col, b = last*Stride + col;
            emit(a, a + 1, b);
            emit(b, a + 1, b + 1);
        }
        first = last;
    }
    for (int i = 0; i < Columns; ++i)
    {
        const int a = (count - 1)*Stride + i;
        emit(count*Stride, a, a + 1);
    }
    return reduced;
}
}
