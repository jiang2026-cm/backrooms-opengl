#pragma once
#include <vector>
#include <cstdint>

// 一张程序化生成的 RGBA8 图片（不读取任何外部图片文件）
struct ImageData
{
    int w = 0;
    int h = 0;
    std::vector<unsigned char> px;   // 4 字节/像素
};

ImageData makeWallpaper(int size, unsigned seed);
ImageData makeCarpet(int size, unsigned seed);
ImageData makeCeiling(int size, unsigned seed);
ImageData makeLightPanel(int size);
ImageData makeExitSign(int size);
