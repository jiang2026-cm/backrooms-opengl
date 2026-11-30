#pragma once

#include <vector>
#include <glm/glm.hpp>

// 顶点：位置 / 法线 / 纹理坐标 / 材质编号
struct Vertex
{
    glm::vec3 pos;
    glm::vec3 normal;
    glm::vec2 uv;
    float mat;
};

// 点光源（对应天花板上的荧光灯，位置与灯罩一致）
struct PointLight
{
    glm::vec3 pos;
    glm::vec3 color;
    float power;      // 基准亮度
    float flicker;    // 闪烁幅度 0~1
    float phase;      // 相位
    float speed;      // 闪烁速度
};

// 网格单元
struct Cell
{
    bool open = false;   // 是否可通行
    int level = 0;       // 地面高度层级（每层 levelStep 米）
    bool light = false;  // 是否挂有荧光灯
};

// 材质编号（与 world.frag 中一致）
enum Material
{
    MAT_WALL = 0,
    MAT_CARPET = 1,
    MAT_CEIL = 2,
    MAT_PANEL = 3,
    MAT_SILHOUETTE = 4,
    MAT_EXIT = 5,
    MAT_COUNT = 6
};

class Scene
{
public:
    // 网格规模：25*25 个 3.2m 单元 => 约 80m × 80m
    int W = 25;
    int H = 25;
    float cellSize = 3.2f;    // 单元边长（米）
    float levelStep = 0.6f;   // 每层高度差（米）
    float wallHeight = 3.0f;  // 墙高（米）

    std::vector<Cell> cells;   // W*H
    std::vector<float> vh;     // (W+1)*(H+1) 顶点地面高度
    std::vector<Vertex> matVerts[MAT_COUNT];
    int matCount[MAT_COUNT] = { 0 };
    std::vector<PointLight> lights;

    glm::ivec2 start{ 1, 1 };
    glm::ivec2 exitCell{ -1, -1 };
    glm::ivec2 silhouetteCell{ -1, -1 };
    glm::vec3 silhouetteFacing{ 0.0f, 0.0f, 1.0f };   // 剪影朝向（走廊一侧）
    glm::vec3 exitFacadeNormal{ 0.0f, 0.0f, 1.0f };   // 出口牌所在墙面的内向法线

    // 统计信息（启动时打印，用于核对硬性约束）
    int corridorCount = 0;     // 长度 >= 5 个单元的直走廊条数
    int branchCount = 0;       // 有三条以上出口的岔路口数量
    bool hasUphill = false;
    bool hasDownhill = false;
    bool hasFlat = false;

    void generate(unsigned seed);

    bool isOpen(int i, int j) const;
    int levelAt(int i, int j) const;
    glm::vec2 cellCenter(int i, int j) const;
    int openNeighbors(int i, int j) const;

    // 地面高度（双线性插值，与渲染出的地板完全一致）
    float floorHeightAt(float x, float z) const;
    float ceilingHeightAt(float x, float z) const;
    // 站立合法性：所在单元可通行，且离封闭侧的墙留出余量
    bool canStand(float x, float z) const;

    void buildMinimapRGBA(std::vector<unsigned char>& out) const;
    glm::vec3 lightColorAt(int idx) const;
};
