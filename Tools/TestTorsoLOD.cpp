#include "../Source/Ward/WardTorsoLOD.h"
#include "../Source/Ward/Profiles.inl"
#include <algorithm>
#include <cassert>
#include <iostream>
#include <limits>
#include <map>
#include <utility>
#include <vector>

namespace
{
using namespace WardTorsoLOD;
using Buffer = std::vector<int>;

void VerifyJob(int job)
{
    int count = 0;
    for (const auto &row : Anatomy)
        if (row[0] == job && !row[1] && row[2] >= 200 && row[2] <= 800)
            ++count;
    const int verts = count*Stride + 1;
    Buffer near, far;
    // FWardSurface::Row と裾キャップに対応する元の索引。
    for (int row = 1; row < count; ++row)
        for (int x = row*Stride; x < (row+1)*Stride - 1; ++x)
            near.insert(near.end(), {x - Stride, x - Stride + 1, x, x, x - Stride + 1, x + 1});
    for (int col = 0; col < Columns; ++col)
    {
        int a = (count - 1)*Stride + col;
        near.insert(near.end(), {verts - 1, a, a + 1});
    }

    auto add = [&](int a, int b, int c) { far.insert(far.end(), {a,b,c}); };
    assert(!BuildFar(Anatomy, job, verts - 1, int(near.size()), add));
    assert(!BuildFar(Anatomy, job, verts, int(near.size()) - 3, add));
    assert(far.empty());
    assert(BuildFar(Anatomy, job, verts, int(near.size()), add));
    assert(far.size() < near.size() && far.size() % 3 == 0);
    // 首から肩までは28段（200～340行）を完全に維持。裾と末端も元と一致。
    assert(std::equal(near.begin(), near.begin() + 28*Columns*6, far.begin()));
    assert(std::equal(near.end()-Columns*9, near.end(), far.end()-Columns*9));

    // 前後で重なる縁は同一の頂点として数え、首輪郭50辺を除き全辺が
    // 反対方向の2面に共有されることを確認する。
    std::map<std::pair<int,int>,std::pair<int,int>> edges;
    for (int half : {0, 1})
    {
        auto weld = [&](int v) {
            assert(v >= 0 && v < verts);
            return v == verts - 1 ? count*50 : (v / Stride)*50 + (v % Stride + half*25) % 50;
        };
        for (std::size_t i = 0; i < far.size(); i += 3)
            for (int k = 0; k < 3; ++k)
            {
                int a = weld(far[i+k]), b = weld(far[i+(k+1)%3]);
                assert(a != b);
                auto &edge = edges[std::minmax(a,b)];
                ++edge.first;
                edge.second += a < b ? 1 : -1;
            }
    }
    int border = 0;
    for (const auto &[edge, use] : edges)
    {
        if (use.first == 1)
        {
            assert(edge.second < 50);
            assert(edge.second-edge.first == 1 || edge.second-edge.first == 49);
            ++border;
        }
        else assert(use.first == 2 && use.second == 0);
    }
    assert(border == 50);
    std::cout << "Job " << job << " torso triangles " << 2*near.size()/3 << " -> " << 2*far.size()/3
              << ", open edges: " << border << '\n';
}
}

int main()
{
    for (int job = 0; job < 3; ++job) VerifyJob(job);
    for (int quality = 0; quality < 3; ++quality)
    {
        double high = quality == 0 ? 800. : quality == 1 ? 1050. : 1350.;
        double low = high - 160.;
        assert(!UseFar(high*high-1., quality, false, true));
        assert(UseFar(high*high, quality, false, true));
        assert(UseFar(low*low, quality, true, true));
        assert(!UseFar(low*low-1., quality, true, true));
        assert(!UseFar(high*high+1., quality, true, false));
        assert(!UseFar(std::numeric_limits<double>::infinity(), quality, true, true));
        assert(!UseFar(std::numeric_limits<double>::quiet_NaN(), quality, false, true));
    }
}
