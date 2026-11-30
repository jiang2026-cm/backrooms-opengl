#include "TextureGen.h"

#include <cmath>
#include <algorithm>

// ===================== 噪声工具 =====================
// 用整数哈希产生 [0,1) 的伪随机值，保证同一坐标每次结果相同（无外部资源）
static inline float hashToFloat(unsigned h)
{
    h ^= h >> 16;
    h *= 0x7feb352du;
    h ^= h >> 15;
    h *= 0x846ca68bu;
    h ^= h >> 16;
    return (float)(h & 0x00ffffffu) / 16777216.0f;
}

static inline float hash2i(int x, int y, unsigned seed)
{
    unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u + seed * 2654435761u;
    return hashToFloat(h);
}

static inline float fade(float t) { return t * t * (3.0f - 2.0f * t); }

// 双线性插值的 value noise
static float valueNoise(float x, float y, unsigned seed)
{
    int xi = (int)std::floor(x);
    int yi = (int)std::floor(y);
    float tx = fade(x - (float)xi);
    float ty = fade(y - (float)yi);
    float a = hash2i(xi,     yi,     seed);
    float b = hash2i(xi + 1, yi,     seed);
    float c = hash2i(xi,     yi + 1, seed);
    float d = hash2i(xi + 1, yi + 1, seed);
    float ab = a + (b - a) * tx;
    float cd = c + (d - c) * tx;
    return ab + (cd - ab) * ty;
}

// 多倍频噪声
static float fbm(float x, float y, int octaves, unsigned seed)
{
    float sum = 0.0f;
    float amp = 0.5f;
    float freq = 1.0f;
    for (int i = 0; i < octaves; ++i)
    {
        sum += amp * valueNoise(x * freq, y * freq, seed + (unsigned)i * 17u);
        freq *= 2.0f;
        amp *= 0.5f;
    }
    return sum;
}

static inline void putPixel(ImageData& img, int x, int y, float r, float g, float b)
{
    r = std::min(1.0f, std::max(0.0f, r));
    g = std::min(1.0f, std::max(0.0f, g));
    b = std::min(1.0f, std::max(0.0f, b));
    size_t idx = ((size_t)y * img.w + x) * 4;
    img.px[idx + 0] = (unsigned char)(r * 255.0f);
    img.px[idx + 1] = (unsigned char)(g * 255.0f);
    img.px[idx + 2] = (unsigned char)(b * 255.0f);
    img.px[idx + 3] = 255;
}

static ImageData allocImage(int size)
{
    ImageData img;
    img.w = size;
    img.h = size;
    img.px.assign((size_t)size * size * 4, 0);
    return img;
}

// ===================== 墙纸 =====================
// 淡黄色墙纸：竖向条纹（模拟一卷卷贴上去的接缝）+ 细颗粒 + 低频污渍
ImageData makeWallpaper(int size, unsigned seed)
{
    ImageData img = allocImage(size);
    for (int y = 0; y < size; ++y)
    {
        for (int x = 0; x < size; ++x)
        {
            float u = (float)x / (float)size;
            float v = (float)y / (float)size;

            // 底色：老墙纸的米黄
            float base_r = 0.76f, base_g = 0.68f, base_b = 0.44f;

            // 每 1/6 宽一条竖向接缝（暗一点），模拟壁纸幅面拼接
            float stripePhase = u * 6.0f;
            float stripe = std::abs(stripePhase - std::round(stripePhase));
            float seam = 1.0f - 0.08f * (1.0f - std::min(1.0f, stripe * 24.0f));

            // 细颗粒
            float grain = (hash2i(x, y, seed) - 0.5f) * 0.055f;

            // 低频污渍：局部发暗、发灰
            float stain = fbm(u * 4.0f, v * 4.0f, 4, seed + 9u);
            stain = std::max(0.0f, stain - 0.55f) * 2.2f;

            // 潮湿水痕：竖向拉长的暗条
            float wet = fbm(u * 18.0f, v * 2.2f, 3, seed + 31u);
            wet = std::max(0.0f, wet - 0.62f) * 2.0f;

            float dark = 1.0f - 0.35f * stain - 0.18f * wet;

            putPixel(img, x, y,
                base_r * seam * dark + grain,
                base_g * seam * dark + grain * 0.9f,
                base_b * seam * dark + grain * 0.7f - stain * 0.04f);
        }
    }
    return img;
}

// ===================== 地毯 =====================
// 灰褐色地毯：短纤维噪声 + 大片脏斑 + 深色纤维条纹
ImageData makeCarpet(int size, unsigned seed)
{
    ImageData img = allocImage(size);
    for (int y = 0; y < size; ++y)
    {
        for (int x = 0; x < size; ++x)
        {
            float u = (float)x / (float)size;
            float v = (float)y / (float)size;

            float base_r = 0.34f, base_g = 0.30f, base_b = 0.23f;

            // 纤维：高频哈希，模仿地毯绒毛
            float fiber = (hash2i(x, y, seed + 3u) - 0.5f) * 0.16f;
            float fiber2 = (hash2i(x / 2, y, seed + 7u) - 0.5f) * 0.07f;

            // 脏斑（低频噪声阈值化）
            float patch = fbm(u * 3.0f, v * 3.0f, 4, seed + 21u);
            patch = std::max(0.0f, patch - 0.48f) * 1.8f;

            // 湿痕：更暗的成片区域
            float damp = fbm(u * 2.0f + 7.0f, v * 2.0f, 3, seed + 55u);
            damp = std::max(0.0f, damp - 0.58f) * 2.4f;

            float dark = 1.0f - 0.30f * patch - 0.45f * damp;

            putPixel(img, x, y,
                base_r * dark + fiber + fiber2,
                base_g * dark + fiber * 0.9f + fiber2 * 0.9f,
                base_b * dark + fiber * 0.75f + fiber2 * 0.75f);
        }
    }
    return img;
}

// ===================== 天花板 =====================
// 老旧的白色矿棉板：方格拼缝 + 麻点 + 轻微霉斑
ImageData makeCeiling(int size, unsigned seed)
{
    ImageData img = allocImage(size);
    const int tile = size / 4;
    for (int y = 0; y < size; ++y)
    {
        for (int x = 0; x < size; ++x)
        {
            float u = (float)x / (float)size;
            float v = (float)y / (float)size;

            float base_r = 0.80f, base_g = 0.79f, base_b = 0.72f;

            // 拼缝
            int gx = x % tile, gy = y % tile;
            float seam = 1.0f;
            if (gx < 3 || gy < 3) seam = 0.78f;

            // 麻点
            float speck = (hash2i(x, y, seed + 5u) > 0.986f) ? -0.12f : 0.0f;
            float grain = (hash2i(x, y, seed + 11u) - 0.5f) * 0.05f;

            // 霉斑（少量，偏绿灰）
            float mold = fbm(u * 5.0f, v * 5.0f, 3, seed + 41u);
            mold = std::max(0.0f, mold - 0.66f) * 2.0f;

            putPixel(img, x, y,
                base_r * seam + grain + speck - mold * 0.10f,
                base_g * seam + grain + speck - mold * 0.05f,
                base_b * seam + grain + speck - mold * 0.02f);
        }
    }
    return img;
}

// ===================== 灯管面板 =====================
// 荧光灯罩：乳白底色 + 细网格 + 边缘暗角
ImageData makeLightPanel(int size)
{
    ImageData img = allocImage(size);
    for (int y = 0; y < size; ++y)
    {
        for (int x = 0; x < size; ++x)
        {
            float u = (float)x / (float)size;
            float v = (float)y / (float)size;

            float base = 0.94f;
            // 灯罩内的细网纹
            float grid = 0.0f;
            if ((x % 12) < 1 || (y % 12) < 1) grid = -0.10f;

            // 边缘压暗，看起来像嵌在天花板里的灯盘
            float edge = std::min(std::min(u, 1.0f - u), std::min(v, 1.0f - v));
            float edgeDark = 0.55f + 0.45f * std::min(1.0f, edge * 8.0f);

            putPixel(img, x, y,
                (base + grid) * edgeDark,
                (base * 0.97f + grid) * edgeDark,
                (base * 0.86f + grid) * edgeDark);
        }
    }
    return img;
}

// ===================== 红色安全出口牌 =====================
// 深红底 + 中央亮块，用作「EXIT」指示灯
ImageData makeExitSign(int size)
{
    ImageData img = allocImage(size);
    for (int y = 0; y < size; ++y)
    {
        for (int x = 0; x < size; ++x)
        {
            float u = (float)x / (float)size;
            float v = (float)y / (float)size;

            // 底色深红，中心偏亮
            float c = 0.55f + 0.35f * std::exp(-((u - 0.5f) * (u - 0.5f) + (v - 0.5f) * (v - 0.5f)) * 8.0f);
            float frame = (u < 0.06f || u > 0.94f || v < 0.10f || v > 0.90f) ? 0.45f : 1.0f;
            putPixel(img, x, y, c * frame, c * frame * 0.10f, c * frame * 0.08f);
        }
    }
    return img;
}
