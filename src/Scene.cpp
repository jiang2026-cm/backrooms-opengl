#include "Scene.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <queue>
#include <random>
#include <vector>

namespace
{
    const float TEX_SCALE = 1.75f;   // 纹理在世界里每 1.75 米重复一次

    inline int gid(int i, int j, int W) { return j * W + i; }

    // 往指定材质桶里压一个四边形（两个三角形）
    void addQuad(std::vector<Vertex>& out,
                 glm::vec3 p0, glm::vec3 p1, glm::vec3 p2, glm::vec3 p3,
                 glm::vec3 n,
                 glm::vec2 t0, glm::vec2 t1, glm::vec2 t2, glm::vec2 t3,
                 float mat)
    {
        out.push_back({ p0, n, t0, mat });
        out.push_back({ p1, n, t1, mat });
        out.push_back({ p2, n, t2, mat });

        out.push_back({ p0, n, t0, mat });
        out.push_back({ p2, n, t2, mat });
        out.push_back({ p3, n, t3, mat });
    }
}

bool Scene::isOpen(int i, int j) const
{
    if (i < 0 || j < 0 || i >= W || j >= H) return false;
    return cells[gid(i, j, W)].open;
}

int Scene::levelAt(int i, int j) const
{
    if (i < 0 || j < 0 || i >= W || j >= H) return 0;
    return cells[gid(i, j, W)].level;
}

glm::vec2 Scene::cellCenter(int i, int j) const
{
    return glm::vec2((i + 0.5f) * cellSize, (j + 0.5f) * cellSize);
}

int Scene::openNeighbors(int i, int j) const
{
    int n = 0;
    if (isOpen(i - 1, j)) ++n;
    if (isOpen(i + 1, j)) ++n;
    if (isOpen(i, j - 1)) ++n;
    if (isOpen(i, j + 1)) ++n;
    return n;
}

float Scene::floorHeightAt(float x, float z) const
{
    float fx = x / cellSize;
    float fz = z / cellSize;
    int i = (int)std::floor(fx);
    int j = (int)std::floor(fz);
    i = std::min(std::max(i, 0), W - 1);
    j = std::min(std::max(j, 0), H - 1);
    float u = std::min(std::max(fx - i, 0.0f), 1.0f);
    float v = std::min(std::max(fz - j, 0.0f), 1.0f);

    auto h = [&](int vi, int vj) { return vh[gid(vi, vj, W + 1)]; };
    float h00 = h(i, j), h10 = h(i + 1, j), h01 = h(i, j + 1), h11 = h(i + 1, j + 1);
    float a = h00 + (h10 - h00) * u;
    float b = h01 + (h11 - h01) * u;
    return a + (b - a) * v;
}

float Scene::ceilingHeightAt(float x, float z) const
{
    return floorHeightAt(x, z) + wallHeight;
}

bool Scene::canStand(float x, float z) const
{
    int i = (int)std::floor(x / cellSize);
    int j = (int)std::floor(z / cellSize);
    if (!isOpen(i, j)) return false;

    // 与封闭侧墙面保持 0.32m 余量，避免相机穿进墙体
    const float margin = 0.32f;
    float lx = x - i * cellSize;
    float lz = z - j * cellSize;
    if (!isOpen(i - 1, j) && lx < margin) return false;
    if (!isOpen(i + 1, j) && lx > cellSize - margin) return false;
    if (!isOpen(i, j - 1) && lz < margin) return false;
    if (!isOpen(i, j + 1) && lz > cellSize - margin) return false;
    return true;
}

void Scene::generate(unsigned seed)
{
    std::mt19937 rng(seed);

    for (int m = 0; m < MAT_COUNT; ++m) { matVerts[m].clear(); matCount[m] = 0; }
    lights.clear();
    cells.assign((size_t)W * H, Cell());

    int mw = (W - 1) / 2;   // 迷宫通道列数
    int mh = (H - 1) / 2;   // 迷宫通道行数

    // 1) 先把所有"通道格"打开，再把墙格按迷宫算法打通
    for (int b = 0; b < mh; ++b)
        for (int a = 0; a < mw; ++a)
            cells[gid(2 * a + 1, 2 * b + 1, W)].open = true;

    std::vector<char> visited((size_t)mw * mh, 0);
    std::vector<std::pair<int, int>> stack;
    stack.push_back({ 0, 0 });
    visited[0] = 1;

    const int dirs[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
    while (!stack.empty())
    {
        int ca = stack.back().first;
        int cb = stack.back().second;
        std::vector<int> cand;
        for (int d = 0; d < 4; ++d)
        {
            int na = ca + dirs[d][0];
            int nb = cb + dirs[d][1];
            if (na < 0 || nb < 0 || na >= mw || nb >= mh) continue;
            if (visited[(size_t)nb * mw + na]) continue;
            cand.push_back(d);
        }
        if (cand.empty()) { stack.pop_back(); continue; }

        int d = cand[rng() % cand.size()];
        int na = ca + dirs[d][0];
        int nb = cb + dirs[d][1];
        // 打通两格之间的墙
        int wi = 2 * ca + 1 + dirs[d][0];
        int wj = 2 * cb + 1 + dirs[d][1];
        cells[gid(wi, wj, W)].open = true;
        visited[(size_t)nb * mw + na] = 1;
        stack.push_back({ na, nb });
    }

    // 2) 编织：随机再开一批隔墙，形成回路、岔口和支路
    for (int j = 1; j < H - 1; ++j)
    {
        for (int i = 1; i < W - 1; ++i)
        {
            if (cells[gid(i, j, W)].open) continue;
            bool oddI = (i & 1) != 0;
            bool oddJ = (j & 1) != 0;
            if (oddI == oddJ) continue;   // 只处理一奇一偶的中间隔墙
            if (oddI)
            {
                if (isOpen(i, j - 1) && isOpen(i, j + 1) && (rng() % 100) < 24)
                    cells[gid(i, j, W)].open = true;
            }
            else
            {
                if (isOpen(i - 1, j) && isOpen(i + 1, j) && (rng() % 100) < 24)
                    cells[gid(i, j, W)].open = true;
            }
        }
    }

    // 3) 额外开辟长直走廊，保证"不少于 6 条走廊"
    auto carveStraight = [&](bool horizontal, int line, int from, int len)
    {
        if (horizontal)
        {
            for (int t = 0; t < len; ++t) cells[gid(2 * (from + t) + 1, 2 * line + 1, W)].open = true;
            for (int t = 1; t < len; ++t) cells[gid(2 * (from + t), 2 * line + 1, W)].open = true;
        }
        else
        {
            for (int t = 0; t < len; ++t) cells[gid(2 * line + 1, 2 * (from + t) + 1, W)].open = true;
            for (int t = 1; t < len; ++t) cells[gid(2 * line + 1, 2 * (from + t), W)].open = true;
        }
    };

    // 4) 统计直走廊条数 / 岔路口数
    auto countStats = [&]()
    {
        corridorCount = 0;
        branchCount = 0;
        for (int j = 0; j < H; ++j)
        {
            int run = 0;
            for (int i = 0; i <= W; ++i)
            {
                bool o = (i < W) && cells[gid(i, j, W)].open;
                if (o) ++run;
                else { if (run >= 6) ++corridorCount; run = 0; }
            }
        }
        for (int i = 0; i < W; ++i)
        {
            int run = 0;
            for (int j = 0; j <= H; ++j)
            {
                bool o = (j < H) && cells[gid(i, j, W)].open;
                if (o) ++run;
                else { if (run >= 6) ++corridorCount; run = 0; }
            }
        }
        for (int j = 0; j < H; ++j)
            for (int i = 0; i < W; ++i)
                if (cells[gid(i, j, W)].open && openNeighbors(i, j) >= 3) ++branchCount;
    };

    int guard = 0;
    do
    {
        countStats();
        if (corridorCount >= 6) break;
        int len = 5 + (int)(rng() % 3);
        if ((rng() % 2) == 0)
            carveStraight(true, (int)(rng() % mh), (int)(rng() % (mw - len + 1)) % (mw - len + 1), len);
        else
            carveStraight(false, (int)(rng() % mw), (int)(rng() % (mh - len + 1)) % (mh - len + 1), len);
    } while (++guard < 30);
    countStats();

    // 若完全没有岔路，强行开一个洞造出岔口
    if (branchCount == 0)
    {
        for (int j = 1; j < H - 1 && branchCount == 0; ++j)
            for (int i = 1; i < W - 1; ++i)
            {
                if (!cells[gid(i, j, W)].open) continue;
                if (openNeighbors(i, j) != 2) continue;
                int di[4] = { 1, -1, 0, 0 };
                int dj[4] = { 0, 0, 1, -1 };
                for (int d = 0; d < 4; ++d)
                {
                    int ni = i + di[d], nj = j + dj[d];
                    if (ni < 1 || nj < 1 || ni >= W - 1 || nj >= H - 1) continue;
                    if (!isOpen(ni, nj))
                    {
                        cells[gid(ni, nj, W)].open = true;
                        break;
                    }
                }
                countStats();
                if (branchCount > 0) break;
            }
    }

    // 5) 高度层级：从起点做 BFS，沿途随机 -1/0/+1，得到下坡、上坡、平地
    std::vector<int> lvl((size_t)W * H, 0);
    std::vector<char> seen((size_t)W * H, 0);
    start = glm::ivec2(1, 1);
    std::vector<std::pair<int, int>> queue;
    queue.push_back({ start.x, start.y });
    lvl[gid(start.x, start.y, W)] = 0;
    seen[gid(start.x, start.y, W)] = 1;

    for (size_t qi = 0; qi < queue.size(); ++qi)
    {
        int ci = queue[qi].first;
        int cj = queue[qi].second;
        for (int d = 0; d < 4; ++d)
        {
            int ni = ci + dirs[d][0];
            int nj = cj + dirs[d][1];
            if (!isOpen(ni, nj)) continue;
            size_t k = (size_t)gid(ni, nj, W);
            if (seen[k]) continue;
            int roll = (int)(rng() % 100);
            int delta = (roll < 7) ? -1 : (roll < 93 ? 0 : 1);
            int nl = lvl[gid(ci, cj, W)] + delta;
            lvl[k] = std::min(2, std::max(-2, nl));
            seen[k] = 1;
            queue.push_back({ ni, nj });
        }
    }

    // 6) 平滑：保证任何相邻可通行单元高度差不超过 1 层（坡道不会变成断崖）
    for (int iter = 0; iter < 60; ++iter)
    {
        bool changed = false;
        for (int j = 0; j < H; ++j)
        {
            for (int i = 0; i < W; ++i)
            {
                size_t k = (size_t)gid(i, j, W);
                if (!cells[k].open) continue;
                int mn = 1000, mx = -1000;
                bool any = false;
                for (int d = 0; d < 4; ++d)
                {
                    int ni = i + dirs[d][0], nj = j + dirs[d][1];
                    if (!isOpen(ni, nj)) continue;
                    int nl = lvl[(size_t)gid(ni, nj, W)];
                    mn = std::min(mn, nl);
                    mx = std::max(mx, nl);
                    any = true;
                }
                if (!any) continue;
                int v = lvl[k];
                int nv = v;
                if (v > mx + 1) nv = mx + 1;
                if (v < mn - 1) nv = mn - 1;
                if (nv != v) { lvl[k] = nv; changed = true; }
            }
        }
        if (!changed) break;
    }

    // 7) 统计上坡 / 下坡 / 平地，并写入单元
    hasUphill = hasDownhill = hasFlat = false;
    for (int j = 0; j < H; ++j)
    {
        for (int i = 0; i < W; ++i)
        {
            size_t k = (size_t)gid(i, j, W);
            if (!cells[k].open) continue;
            cells[k].level = lvl[k];
            if (isOpen(i + 1, j))
            {
                int d = lvl[(size_t)gid(i + 1, j, W)] - lvl[k];
                if (d > 0) hasUphill = true;
                if (d < 0) hasDownhill = true;
                if (d == 0) hasFlat = true;
            }
            if (isOpen(i, j + 1))
            {
                int d = lvl[(size_t)gid(i, j + 1, W)] - lvl[k];
                if (d > 0) hasUphill = true;
                if (d < 0) hasDownhill = true;
                if (d == 0) hasFlat = true;
            }
        }
    }

    // 8) 顶点高度场：共享顶点取周围可通行单元里"最低"的那层，
    //    这样高度变化只发生在较高的那一个格子里，形成一段完整的坡，
    //    其余格子保持水平地面（否则整片地板会像波浪一样起伏）
    vh.assign((size_t)(W + 1) * (H + 1), 0.0f);
    for (int j = 0; j <= H; ++j)
    {
        for (int i = 0; i <= W; ++i)
        {
            float sum = 0.0f;
            int n = 0;
            // 周围四个单元：(i-1,j-1) (i,j-1) (i-1,j) (i,j)
            for (int cj = j - 1; cj <= j; ++cj)
            {
                for (int ci = i - 1; ci <= i; ++ci)
                {
                    if (ci < 0 || cj < 0 || ci >= W || cj >= H) continue;
                    size_t k = (size_t)gid(ci, cj, W);
                    if (!cells[k].open) continue;
                    sum += cells[k].level * levelStep;
                    ++n;
                }
            }
            vh[(size_t)gid(i, j, W + 1)] = (n > 0) ? sum / (float)n : 0.0f;
        }
    }

    auto vhAt = [&](int i, int j) { return vh[(size_t)gid(i, j, W + 1)]; };

    // 9) 布灯：荧光灯挂在天花板上，灯罩位置与光源位置一致
    std::vector<glm::ivec2> lampCells;
    for (int j = 1; j < H - 1; ++j)
    {
        for (int i = 1; i < W - 1; ++i)
        {
            if (!isOpen(i, j)) continue;
            // 与已有灯保持距离，走廊里大约每 8~10 米一盏
            bool tooClose = false;
            for (const auto& c : lampCells)
                if (std::abs(c.x - i) + std::abs(c.y - j) <= 2) { tooClose = true; break; }
            if (tooClose) continue;
            if ((rng() % 100) >= 26) continue;

            cells[gid(i, j, W)].light = true;
            lampCells.push_back({ i, j });

            float cx = (i + 0.5f) * cellSize;
            float cz = (j + 0.5f) * cellSize;
            // 用格子的四个角高度取平均，保证光源一定在灯罩/天花板下面
            float cy = (vhAt(i, j) + vhAt(i + 1, j) + vhAt(i, j + 1) + vhAt(i + 1, j + 1)) * 0.25f
                     + wallHeight - 0.24f;

            PointLight L;
            L.pos = glm::vec3(cx, cy, cz);
            L.color = glm::vec3(1.0f, 0.93f, 0.74f);
            L.power = 2.6f + (float)(rng() % 100) * 0.004f;
            L.flicker = 0.04f + (float)(rng() % 100) * 0.0012f;
            L.phase = (float)(rng() % 1000) * 0.00628f;
            L.speed = 0.7f + (float)(rng() % 100) * 0.01f;
            lights.push_back(L);
        }
    }
    if (lights.size() < 2) // 极端情况下兜底，保证至少两盏
    {
        for (int i = 1; i < W - 1 && lights.size() < 2; ++i)
            for (int j = 1; j < H - 1 && lights.size() < 2; ++j)
            {
                if (!isOpen(i, j)) continue;
                cells[gid(i, j, W)].light = true;
                PointLight L;
                L.pos = glm::vec3((i + 0.5f) * cellSize,
                                  (vhAt(i, j) + vhAt(i + 1, j) + vhAt(i, j + 1) + vhAt(i + 1, j + 1)) * 0.25f
                                      + wallHeight - 0.24f,
                                  (j + 0.5f) * cellSize);
                L.color = glm::vec3(1.0f, 0.93f, 0.74f);
                L.power = 2.6f; L.flicker = 0.06f; L.phase = 1.0f; L.speed = 1.2f;
                lights.push_back(L);
            }
    }

    // 10) 求离起点最远的单元（用于安全出口牌和远处的剪影）
    std::vector<int> dist((size_t)W * H, -1);
    std::vector<int> bfs;
    bfs.push_back(gid(start.x, start.y, W));
    dist[gid(start.x, start.y, W)] = 0;
    for (size_t qi = 0; qi < bfs.size(); ++qi)
    {
        int cur = bfs[qi];
        int ci = cur % W, cj = cur / W;
        for (int d = 0; d < 4; ++d)
        {
            int ni = ci + dirs[d][0], nj = cj + dirs[d][1];
            if (!isOpen(ni, nj)) continue;
            int nk = gid(ni, nj, W);
            if (dist[nk] >= 0) continue;
            dist[nk] = dist[cur] + 1;
            bfs.push_back(nk);
        }
    }
    int farK = gid(start.x, start.y, W), farD = -1;
    for (int k = 0; k < W * H; ++k)
        if (dist[k] > farD) { farD = dist[k]; farK = k; }
    exitCell = glm::ivec2(farK % W, farK / W);

    silhouetteCell = glm::ivec2(-1, -1);
    int silD = -1, silK = -1;
    for (int k = 0; k < W * H; ++k)
    {
        if (dist[k] < 0) continue;
        int ci = k % W, cj = k / W;
        if (std::abs(ci - exitCell.x) + std::abs(cj - exitCell.y) <= 1) continue;
        if (dist[k] > silD) { silD = dist[k]; silK = k; }
    }
    if (silK >= 0) silhouetteCell = glm::ivec2(silK % W, silK / W);

    // 11) 生成几何
    for (int j = 0; j < H; ++j)
    {
        for (int i = 0; i < W; ++i)
        {
            if (!isOpen(i, j)) continue;

            float x0 = i * cellSize, x1 = (i + 1) * cellSize;
            float z0 = j * cellSize, z1 = (j + 1) * cellSize;
            float h00 = vhAt(i, j), h10 = vhAt(i + 1, j), h01 = vhAt(i, j + 1), h11 = vhAt(i + 1, j + 1);

            // 地板（地毯）
            addQuad(matVerts[MAT_CARPET],
                    { x0, h00, z0 }, { x1, h10, z0 }, { x1, h11, z1 }, { x0, h01, z1 },
                    { 0.0f, 1.0f, 0.0f },
                    { x0 / TEX_SCALE, z0 / TEX_SCALE }, { x1 / TEX_SCALE, z0 / TEX_SCALE },
                    { x1 / TEX_SCALE, z1 / TEX_SCALE }, { x0 / TEX_SCALE, z1 / TEX_SCALE },
                    (float)MAT_CARPET);

            // 天花板
            addQuad(matVerts[MAT_CEIL],
                    { x0, h00 + wallHeight, z0 }, { x1, h10 + wallHeight, z0 },
                    { x1, h11 + wallHeight, z1 }, { x0, h01 + wallHeight, z1 },
                    { 0.0f, -1.0f, 0.0f },
                    { x0 / TEX_SCALE, z0 / TEX_SCALE }, { x1 / TEX_SCALE, z0 / TEX_SCALE },
                    { x1 / TEX_SCALE, z1 / TEX_SCALE }, { x0 / TEX_SCALE, z1 / TEX_SCALE },
                    (float)MAT_CEIL);

            // 四面墙：邻居不可通行才立墙，墙体从该边地面高度长到天花高度
            auto wall = [&](glm::vec3 a, glm::vec3 b, glm::vec3 n, float len)
            {
                glm::vec3 t0(0.0f, 0.0f, 0.0f);
                addQuad(matVerts[MAT_WALL],
                        a, b, b + glm::vec3(0.0f, wallHeight, 0.0f), a + glm::vec3(0.0f, wallHeight, 0.0f),
                        n,
                        { 0.0f, 0.0f }, { len / TEX_SCALE, 0.0f },
                        { len / TEX_SCALE, wallHeight / TEX_SCALE }, { 0.0f, wallHeight / TEX_SCALE },
                        (float)MAT_WALL);
            };

            if (!isOpen(i - 1, j))
                wall({ x0, h00, z0 }, { x0, h01, z1 }, { 1, 0, 0 }, cellSize);
            if (!isOpen(i + 1, j))
                wall({ x1, h11, z1 }, { x1, h10, z0 }, { -1, 0, 0 }, cellSize);
            if (!isOpen(i, j - 1))
                wall({ x0, h00, z0 }, { x1, h10, z0 }, { 0, 0, 1 }, cellSize);
            if (!isOpen(i, j + 1))
                wall({ x1, h11, z1 }, { x0, h01, z1 }, { 0, 0, -1 }, cellSize);

            // 灯罩（发光面），朝向与走廊走向一致
            if (cells[gid(i, j, W)].light)
            {
                float cx = (i + 0.5f) * cellSize;
                float cz = (j + 0.5f) * cellSize;
                float cy = (h00 + h10 + h01 + h11) * 0.25f + wallHeight - 0.04f;
                bool alongX = isOpen(i - 1, j) && isOpen(i + 1, j);
                float lx = alongX ? 1.9f : 0.55f;
                float lz = alongX ? 0.55f : 1.9f;
                addQuad(matVerts[MAT_PANEL],
                        { cx - lx * 0.5f, cy, cz - lz * 0.5f }, { cx + lx * 0.5f, cy, cz - lz * 0.5f },
                        { cx + lx * 0.5f, cy, cz + lz * 0.5f }, { cx - lx * 0.5f, cy, cz + lz * 0.5f },
                        { 0.0f, -1.0f, 0.0f },
                        { 0.0f, 0.0f }, { 1.0f, 0.0f }, { 1.0f, 1.0f }, { 0.0f, 1.0f },
                        (float)MAT_PANEL);
            }
        }
    }

    // 12) 安全出口牌：贴在最远单元的一面封闭墙上，配一盏微弱的红光源
    if (exitCell.x >= 0)
    {
        int i = exitCell.x, j = exitCell.y;
        float cx = (i + 0.5f) * cellSize;
        float cz = (j + 0.5f) * cellSize;
        float fy = (vhAt(i, j) + vhAt(i + 1, j) + vhAt(i, j + 1) + vhAt(i + 1, j + 1)) * 0.25f;
        float signY = fy + 2.05f;
        float sw = 0.46f, sh = 0.15f;

        // 选一面封闭的墙放牌子
        glm::vec3 n(0, 0, 1);
        glm::vec3 center(cx, signY, cz);
        float off = 0.02f;
        bool placed = false;
        if (!isOpen(i, j - 1))
        {
            center = glm::vec3(cx, signY, j * cellSize + off);
            n = glm::vec3(0, 0, 1);
            addQuad(matVerts[MAT_EXIT],
                    center + glm::vec3(-sw, -sh, 0), center + glm::vec3(sw, -sh, 0),
                    center + glm::vec3(sw, sh, 0), center + glm::vec3(-sw, sh, 0), n,
                    { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 }, (float)MAT_EXIT);
            placed = true;
        }
        else if (!isOpen(i, j + 1))
        {
            center = glm::vec3(cx, signY, (j + 1) * cellSize - off);
            n = glm::vec3(0, 0, -1);
            addQuad(matVerts[MAT_EXIT],
                    center + glm::vec3(sw, -sh, 0), center + glm::vec3(-sw, -sh, 0),
                    center + glm::vec3(-sw, sh, 0), center + glm::vec3(sw, sh, 0), n,
                    { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 }, (float)MAT_EXIT);
            placed = true;
        }
        else if (!isOpen(i - 1, j))
        {
            center = glm::vec3(i * cellSize + off, signY, cz);
            n = glm::vec3(1, 0, 0);
            addQuad(matVerts[MAT_EXIT],
                    center + glm::vec3(0, -sh, sw), center + glm::vec3(0, -sh, -sw),
                    center + glm::vec3(0, sh, -sw), center + glm::vec3(0, sh, sw), n,
                    { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 }, (float)MAT_EXIT);
            placed = true;
        }
        else if (!isOpen(i + 1, j))
        {
            center = glm::vec3((i + 1) * cellSize - off, signY, cz);
            n = glm::vec3(-1, 0, 0);
            addQuad(matVerts[MAT_EXIT],
                    center + glm::vec3(0, -sh, -sw), center + glm::vec3(0, -sh, sw),
                    center + glm::vec3(0, sh, sw), center + glm::vec3(0, sh, -sw), n,
                    { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 }, (float)MAT_EXIT);
            placed = true;
        }

        if (placed)
        {
            exitFacadeNormal = n;
            PointLight L;
            L.pos = center + n * 0.45f;
            L.color = glm::vec3(1.0f, 0.16f, 0.10f);
            L.power = 0.55f;
            L.flicker = 0.10f;
            L.phase = 2.3f;
            L.speed = 0.55f;
            lights.push_back(L);
        }
    }

    // 13) 远处的黑色剪影（低恐元素：只在雾里隐约可见，走近就淡出）
    if (silhouetteCell.x >= 0)
    {
        int i = silhouetteCell.x, j = silhouetteCell.y;
        float cx = (i + 0.5f) * cellSize;
        float cz = (j + 0.5f) * cellSize;
        float fy = vhAt(i, j);

        // 朝向某个开阔方向
        glm::vec3 n(0, 0, 1);
        if (isOpen(i, j + 1)) { cz = j * cellSize + 0.55f; n = glm::vec3(0, 0, 1); }
        else if (isOpen(i, j - 1)) { cz = (j + 1) * cellSize - 0.55f; n = glm::vec3(0, 0, -1); }
        else if (isOpen(i + 1, j)) { cx = i * cellSize + 0.55f; n = glm::vec3(1, 0, 0); }
        else if (isOpen(i - 1, j)) { cx = (i + 1) * cellSize - 0.55f; n = glm::vec3(-1, 0, 0); }

        glm::vec3 right = glm::normalize(glm::cross(n, glm::vec3(0, 1, 0)));

        auto billboard = [&](float halfW, float y0, float y1)
        {
            glm::vec3 base(cx, fy + y0, cz);
            addQuad(matVerts[MAT_SILHOUETTE],
                    base - right * halfW, base + right * halfW,
                    glm::vec3(cx, fy + y1, cz) + right * halfW, glm::vec3(cx, fy + y1, cz) - right * halfW,
                    n, { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 }, (float)MAT_SILHOUETTE);
        };
        billboard(0.28f, 0.0f, 1.52f);   // 身体
        billboard(0.13f, 1.56f, 1.82f);  // 头
        silhouetteFacing = n;
    }

    for (int m = 0; m < MAT_COUNT; ++m) matCount[m] = (int)matVerts[m].size();

    std::cout << "[Scene] seed=" << seed
              << "  corridors=" << corridorCount
              << "  junctions=" << branchCount
              << "  uphill=" << hasUphill << " downhill=" << hasDownhill << " flat=" << hasFlat
              << "  lights=" << lights.size()
              << "  exit=(" << exitCell.x << "," << exitCell.y << ")"
              << "  silhouette=(" << silhouetteCell.x << "," << silhouetteCell.y << ")"
              << "  tris=" << (matCount[0] + matCount[1] + matCount[2] + matCount[3]) / 3
              << std::endl;
}

void Scene::buildMinimapRGBA(std::vector<unsigned char>& out) const
{
    out.assign((size_t)W * H * 4, 0);
    for (int j = 0; j < H; ++j)
    {
        for (int i = 0; i < W; ++i)
        {
            size_t k = (size_t)gid(i, j, W);
            size_t o = k * 4;
            if (!cells[k].open)
            {
                out[o + 0] = 18; out[o + 1] = 18; out[o + 2] = 20; out[o + 3] = 255;
            }
            else
            {
                // 高层的区域画得亮一点，方便看出上下坡
                float b = 0.55f + cells[k].level * 0.07f;
                b = std::min(0.85f, std::max(0.35f, b));
                unsigned char c = (unsigned char)(b * 190.0f);
                out[o + 0] = c; out[o + 1] = c; out[o + 2] = (unsigned char)(c * 0.85f); out[o + 3] = 255;
            }
            if (cells[k].light)
            {
                out[o + 0] = 255; out[o + 1] = 238; out[o + 2] = 160;
            }
        }
    }
    // 安全出口标记成红色
    if (exitCell.x >= 0)
    {
        size_t o = (size_t)gid(exitCell.x, exitCell.y, W) * 4;
        out[o + 0] = 230; out[o + 1] = 40; out[o + 2] = 35;
    }
    // 起点标记成绿色
    size_t o = (size_t)gid(start.x, start.y, W) * 4;
    out[o + 0] = 90; out[o + 1] = 230; out[o + 2] = 120;
}

glm::vec3 Scene::lightColorAt(int idx) const
{
    if (idx < 0 || idx >= (int)lights.size()) return glm::vec3(1.0f);
    return lights[idx].color;
}
