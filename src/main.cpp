#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include "Camera.h"
#include "Renderer.h"
#include "Scene.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include <glm/gtc/matrix_transform.hpp>

// ===================== 全局状态 =====================
static Camera* g_cam = nullptr;
static float g_lastX = 640.0f;
static float g_lastY = 360.0f;
static bool  g_firstMouse = true;
static bool  g_shotMode = false;

// ===================== 基础工具 =====================
static std::string resolveShaderDir()
{
    std::vector<std::string> cands = {
        "shaders", "../shaders", "../../shaders", "../../../shaders",
        "D:/OpenGL/Backrooms/shaders"
    };
    for (const auto& c : cands)
    {
        std::ifstream f(c + "/world.vert");
        if (f.good()) return c;
    }
    return "shaders";
}

static bool saveBMP(const std::string& path, int w, int h, const std::vector<unsigned char>& rgba)
{
    // 24 位 BMP，行序自下而上（与 glReadPixels 一致）
    const int rowSize = (w * 3 + 3) & ~3;
    const int dataSize = rowSize * h;
    const int fileSize = 54 + dataSize;

    std::vector<unsigned char> header(54, 0);
    header[0] = 'B'; header[1] = 'M';
    header[2] = (unsigned char)(fileSize & 0xff);
    header[3] = (unsigned char)((fileSize >> 8) & 0xff);
    header[4] = (unsigned char)((fileSize >> 16) & 0xff);
    header[5] = (unsigned char)((fileSize >> 24) & 0xff);
    header[10] = 54;
    header[14] = 40;
    int32_t dw = w, dh = h;
    std::memcpy(&header[18], &dw, 4);
    std::memcpy(&header[22], &dh, 4);
    header[26] = 1;
    header[28] = 24;
    std::memcpy(&header[34], &dataSize, 4);

    std::ofstream out(path, std::ios::binary);
    if (!out) return false;
    out.write((const char*)header.data(), header.size());

    std::vector<unsigned char> row(rowSize, 0);
    for (int y = 0; y < h; ++y)
    {
        const unsigned char* src = rgba.data() + (size_t)y * w * 4;
        for (int x = 0; x < w; ++x)
        {
            row[x * 3 + 0] = src[x * 4 + 2];   // B
            row[x * 3 + 1] = src[x * 4 + 1];   // G
            row[x * 3 + 2] = src[x * 4 + 0];   // R
        }
        out.write((const char*)row.data(), rowSize);
    }
    return true;
}

// ===================== 输入回调 =====================
static void mouseCallback(GLFWwindow*, double xpos, double ypos)
{
    if (!g_cam || g_shotMode) return;
    if (g_firstMouse)
    {
        g_lastX = (float)xpos;
        g_lastY = (float)ypos;
        g_firstMouse = false;
    }
    float dx = (float)xpos - g_lastX;
    float dy = g_lastY - (float)ypos;
    g_lastX = (float)xpos;
    g_lastY = (float)ypos;
    g_cam->ProcessMouseMovement(dx, dy);
}

static void scrollCallback(GLFWwindow*, double, double yoffset)
{
    if (g_cam && !g_shotMode) g_cam->ProcessMouseScroll((float)yoffset);
}

// ===================== 画一帧 =====================
static void drawFrame(Renderer& renderer, const Scene& scene,
                      const glm::vec3& pos, float yaw, float pitch,
                      float time, int w, int h)
{
    Camera cam(pos, glm::vec3(0.0f, 1.0f, 0.0f), yaw, pitch);
    glm::mat4 view = cam.GetViewMatrix();
    glm::mat4 proj = glm::perspective(glm::radians(58.0f), (float)w / (float)h, 0.05f, 260.0f);

    // 远处剪影的淡出量：9 米内完全消失，17 米外完全可见
    float silAlpha = 0.0f;
    if (scene.silhouetteCell.x >= 0)
    {
        glm::vec2 c = scene.cellCenter(scene.silhouetteCell.x, scene.silhouetteCell.y);
        float d = glm::length(glm::vec2(pos.x, pos.z) - c);
        silAlpha = std::min(1.0f, std::max(0.0f, (d - 9.0f) / 8.0f)) * 0.92f;
    }

    glViewport(0, 0, w, h);
    glClearColor(0.052f, 0.047f, 0.038f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    renderer.drawWorld(scene, view, proj, pos, time, silAlpha);
    renderer.drawHUD(w, h, scene, pos, yaw);
}

// ===================== 截图模式（生成文档用的场景图）=====================
struct ShotSetup
{
    std::string file;   // 纯 ASCII 文件名，避免编码问题
    glm::vec3 pos;
    float yaw;
    float pitch;
};

struct Candidate
{
    int i = 0, j = 0;
    float score = 0.0f;
    float yaw = 0.0f;
    float pitch = 0.0f;
    int di = 0, dj = 0;   // 朝向（用于把相机往后挪几格再取景）
};

static int openDepth(const Scene& s, int i, int j, int di, int dj)
{
    int d = 0, ci = i, cj = j;
    while (s.isOpen(ci + di, cj + dj) && d < 12)
    {
        ci += di;
        cj += dj;
        ++d;
    }
    return d;
}

// 找最长的可直行方向：返回偏航角，depth 为该方向能看多远
static float yawAlongCorridor(const Scene& s, int i, int j, int* depth = nullptr,
                              int* outDi = nullptr, int* outDj = nullptr)
{
    int best = -1, bi = 0, bj = 0;
    const int dirs[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
    for (int d = 0; d < 4; ++d)
    {
        int len = openDepth(s, i, j, dirs[d][0], dirs[d][1]);
        if (len > best) { best = len; bi = dirs[d][0]; bj = dirs[d][1]; }
    }
    if (depth) *depth = best;
    if (outDi) *outDi = bi;
    if (outDj) *outDj = bj;
    return glm::degrees(std::atan2((float)bj, (float)bi));
}

static int runShots(Scene& scene, Renderer& renderer, int w, int h, const std::string& outDir)
{
    std::vector<ShotSetup> shots;

    auto farEnough = [&](const glm::vec3& p, float r)
    {
        for (const auto& s : shots)
            if (glm::length(s.pos - p) < r) return false;
        return true;
    };

    auto addCell = [&](const std::string& file, int i, int j, float yaw, float pitch, float r) -> bool
    {
        glm::vec2 c = scene.cellCenter(i, j);
        glm::vec3 p(c.x, scene.floorHeightAt(c.x, c.y) + 1.62f, c.y);
        if (!farEnough(p, r)) return false;
        shots.push_back({ file, p, yaw, pitch });
        return true;
    };

    auto addBest = [&](std::vector<Candidate>& cands, const std::string& file)
    {
        std::sort(cands.begin(), cands.end(), [](const Candidate& a, const Candidate& b)
        {
            return a.score > b.score;
        });
        float radii[3] = { 12.0f, 6.0f, 2.5f };
        for (float r : radii)
        {
            for (const Candidate& c : cands)
            {
                // 相机往视线反方向退 3/2/1 格，画面里才有走廊纵深，而不是贴脸一面墙
                for (int steps = 3; steps >= 0; --steps)
                {
                    int ci = c.i, cj = c.j;
                    bool ok = true;
                    for (int t = 0; t < steps; ++t)
                    {
                        if (!scene.isOpen(ci - c.di, cj - c.dj)) { ok = false; break; }
                        ci -= c.di;
                        cj -= c.dj;
                    }
                    if (!ok) continue;
                    if (addCell(file, ci, cj, c.yaw, c.pitch, r)) return true;
                }
            }
        }
        return false;
    };

    int sx = scene.start.x, sy = scene.start.y;

    std::vector<Candidate> lamp, lit, dark, up, down, junction, longCorr, highLevel;

    for (int j = 1; j < scene.H - 1; ++j)
    {
        for (int i = 1; i < scene.W - 1; ++i)
        {
            if (!scene.isOpen(i, j)) continue;
            int k = j * scene.W + i;
            float away = (float)(std::abs(i - sx) + std::abs(j - sy));
            int depth = 0, di = 0, dj = 0;
            float yawC = yawAlongCorridor(scene, i, j, &depth, &di, &dj);

            if (scene.cells[k].light)
            {
                lamp.push_back({ i, j, away, yawC, 15.0f, di, dj });
                lit.push_back({ i, j, away, yawC, -4.0f, di, dj });
            }

            if (!scene.cells[k].light)
            {
                float dmin = 1e9f;
                for (const auto& L : scene.lights)
                {
                    glm::vec2 cp = scene.cellCenter(i, j);
                    dmin = std::min(dmin, glm::length(glm::vec2(L.pos.x, L.pos.z) - cp));
                }
                dark.push_back({ i, j, dmin, yawC, 2.0f, di, dj });
            }

            longCorr.push_back({ i, j, (float)depth * 10.0f + away * 0.5f, yawC, -2.0f, di, dj });

            if (scene.openNeighbors(i, j) >= 3)
                junction.push_back({ i, j, (float)scene.openNeighbors(i, j) * 10.0f - away, yawC, -2.0f, di, dj });

            highLevel.push_back({ i, j, (float)scene.levelAt(i, j) * 20.0f + away * 0.3f, yawC, -3.0f, di, dj });

            const int dirs[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
            for (int d = 0; d < 4; ++d)
            {
                int ni = i + dirs[d][0], nj = j + dirs[d][1];
                if (!scene.isOpen(ni, nj)) continue;
                int nl = scene.levelAt(ni, nj) - scene.levelAt(i, j);
                float yawD = glm::degrees(std::atan2((float)dirs[d][1], (float)dirs[d][0]));
                float behindUp = scene.isOpen(i - dirs[d][0], j - dirs[d][1]) ? 40.0f : 0.0f;
                if (nl > 0) up.push_back({ i, j, away + behindUp, yawD, 3.0f, dirs[d][0], dirs[d][1] });
                if (nl < 0) down.push_back({ i, j, away + behindUp, yawD, -3.0f, dirs[d][0], dirs[d][1] });
            }
        }
    }

    addBest(lamp, "01_lamp_fixture.bmp");
    addBest(lit, "02_lit_corridor.bmp");
    addBest(dark, "03_dark_corridor.bmp");
    addBest(longCorr, "04_long_corridor.bmp");
    addBest(up, "05_uphill.bmp");
    addBest(down, "06_downhill.bmp");
    addBest(junction, "07_junction.bmp");

    // 安全出口牌：站在身后的走廊里，隔着一两格看死胡同尽头的红牌
    if (scene.exitCell.x >= 0)
    {
        int ei = scene.exitCell.x, ej = scene.exitCell.y;
        const int dirs[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
        int di = 0, dj = 0;
        for (int d = 0; d < 4; ++d)
            if (scene.isOpen(ei + dirs[d][0], ej + dirs[d][1])) { di = dirs[d][0]; dj = dirs[d][1]; break; }

        int ci = ei, cj = ej, steps = 0;
        while (steps < 2 && scene.isOpen(ci + di, cj + dj))
        {
            ci += di;
            cj += dj;
            ++steps;
        }
        float yaw = glm::degrees(std::atan2((float)-dj, (float)-di));
        if (!addCell("08_exit_sign.bmp", ci, cj, yaw, 1.0f, 0.0f))
            std::cout << "[Shots] 出口牌镜头与已有镜头过近，跳过" << std::endl;
    }

    // 远处的剪影：沿走廊退到十几米外回望
    if (scene.silhouetteCell.x >= 0)
    {
        glm::vec3 f = scene.silhouetteFacing;
        int ci = scene.silhouetteCell.x, cj = scene.silhouetteCell.y;
        int di = (int)std::round(f.x), dj = (int)std::round(f.z);
        int steps = 0;
        while (steps < 6 && scene.isOpen(ci + di, cj + dj))
        {
            ci += di;
            cj += dj;
            ++steps;
        }
        float yaw = glm::degrees(std::atan2((float)-dj, (float)-di));
        if (!addCell("09_silhouette.bmp", ci, cj, yaw, 0.0f, 0.0f))
            std::cout << "[Shots] 剪影镜头与已有镜头过近，跳过（steps=" << steps << "）" << std::endl;
    }
    else
    {
        std::cout << "[Shots] 本局没有生成剪影" << std::endl;
    }

    addBest(highLevel, "10_high_level.bmp");

    // 万一还不够 6 张，用其他格子补齐
    int idx = 0;
    while (shots.size() < 6 && idx < scene.W * scene.H)
    {
        int i = idx % scene.W, j = idx / scene.W;
        ++idx;
        if (!scene.isOpen(i, j)) continue;
        char name[64];
        std::snprintf(name, sizeof(name), "10_fill_%02d.bmp", (int)shots.size() + 1);
        addCell(name, i, j, yawAlongCorridor(scene, i, j), 0.0f, 2.0f);
    }

    std::cout << "[Shots] 共 " << shots.size() << " 张，输出目录: " << outDir << std::endl;

    std::vector<unsigned char> pixels((size_t)w * h * 4);
    for (size_t s = 0; s < shots.size(); ++s)
    {
        drawFrame(renderer, scene, shots[s].pos, shots[s].yaw, shots[s].pitch, 3.0f, w, h);
        glFinish();
        glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        std::string path = outDir + "\\" + shots[s].file;
        if (saveBMP(path, w, h, pixels)) std::cout << "  保存 " << path << std::endl;
        else std::cout << "  保存失败 " << path << std::endl;
        glfwSwapBuffers(glfwGetCurrentContext());
    }
    return 0;
}

// ===================== 主程序 =====================
int main(int argc, char** argv)
{
    int winW = 1280, winH = 720;
    unsigned seed = (unsigned)std::time(nullptr);
    std::string shotsDir;
    bool wantShots = false;

    for (int i = 1; i < argc; ++i)
    {
        std::string a = argv[i];
        if (a == "--shots") wantShots = true;
        else if (a == "--seed" && i + 1 < argc) seed = (unsigned)std::atoi(argv[++i]);
        else if (a == "--out" && i + 1 < argc) shotsDir = argv[++i];
    }
    if (shotsDir.empty()) shotsDir = "screenshots";

    if (!glfwInit())
    {
        std::cout << "GLFW 初始化失败" << std::endl;
        return -1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);

    GLFWwindow* window = glfwCreateWindow(winW, winH, "Backrooms", nullptr, nullptr);
    if (!window)
    {
        std::cout << "窗口创建失败" << std::endl;
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        std::cout << "GLAD 初始化失败" << std::endl;
        return -1;
    }

    g_shotMode = wantShots;
    glfwSetCursorPosCallback(window, mouseCallback);
    glfwSetScrollCallback(window, scrollCallback);
    if (!wantShots)
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    Scene scene;
    scene.generate(seed);

    Renderer renderer;
    if (!renderer.init(resolveShaderDir()))
    {
        std::cout << "渲染器初始化失败" << std::endl;
        return -1;
    }
    renderer.uploadWorld(scene);
    renderer.updateMinimap(scene);

    // 相机放在起点单元中心，朝向最长的走廊方向
    glm::vec2 startC = scene.cellCenter(scene.start.x, scene.start.y);
    float yaw = yawAlongCorridor(scene, scene.start.x, scene.start.y);
    glm::vec3 camPos(startC.x, scene.floorHeightAt(startC.x, startC.y) + 1.62f, startC.y);

    Camera camera(camPos, glm::vec3(0.0f, 1.0f, 0.0f), yaw, 0.0f);
    camera.MovementSpeed = 3.1f;
    camera.MouseSensitivity = 0.09f;
    g_cam = &camera;

    if (wantShots)
    {
        int rc = runShots(scene, renderer, winW, winH, shotsDir);
        glfwDestroyWindow(window);
        glfwTerminate();
        return rc;
    }

    std::cout << "操作：WASD 移动 / 鼠标转视角 / Shift 快走 / F2 截图 / ESC 退出" << std::endl;

    double lastTime = glfwGetTime();
    float fpsAcc = 0.0f;
    int fpsFrames = 0;
    float minimapTimer = 0.0f;
    float camY = camPos.y;

    while (!glfwWindowShouldClose(window))
    {
        double now = glfwGetTime();
        float dt = (float)(now - lastTime);
        lastTime = now;
        if (dt > 0.06f) dt = 0.06f;
        if (dt < 0.0001f) dt = 0.0001f;

        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(window, true);

        // ---- 移动 + 碰撞 ----
        float yawRad = glm::radians(camera.Yaw);
        glm::vec3 front(std::cos(yawRad), 0.0f, std::sin(yawRad));
        glm::vec3 right(-std::sin(yawRad), 0.0f, std::cos(yawRad));
        glm::vec3 wish(0.0f);

        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) wish += front;
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) wish -= front;
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) wish += right;
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) wish -= right;

        float speed = camera.MovementSpeed;
        if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) speed *= 1.7f;

        if (glm::length(wish) > 0.0001f)
        {
            wish = glm::normalize(wish) * speed * dt;
            glm::vec3 p = camera.Position;
            if (scene.canStand(p.x + wish.x, p.z + wish.z))
                camera.Position = glm::vec3(p.x + wish.x, p.y, p.z + wish.z);
            else if (scene.canStand(p.x + wish.x, p.z))
                camera.Position = glm::vec3(p.x + wish.x, p.y, p.z);
            else if (scene.canStand(p.x, p.z + wish.z))
                camera.Position = glm::vec3(p.x, p.y, p.z + wish.z);
        }

        // 视线高度跟随地面高度（上下坡时平滑过渡）
        float targetY = scene.floorHeightAt(camera.Position.x, camera.Position.z) + 1.62f;
        camY = camY + (targetY - camY) * std::min(1.0f, dt * 12.0f);
        camera.Position.y = camY;

        // ---- 绘制 ----
        drawFrame(renderer, scene, camera.Position, camera.Yaw, camera.Pitch, (float)now, winW, winH);
        glfwSwapBuffers(window);

        // ---- F2 手动截图 ----
        if (glfwGetKey(window, GLFW_KEY_F2) == GLFW_PRESS)
        {
            static double lastShot = 0.0;
            if (now - lastShot > 0.6)
            {
                lastShot = now;
                std::vector<unsigned char> px((size_t)winW * winH * 4);
                glReadPixels(0, 0, winW, winH, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
                char path[256];
                std::snprintf(path, sizeof(path), "shot_%03d.bmp", (int)(now * 10.0) % 1000);
                if (saveBMP(path, winW, winH, px)) std::cout << "截图已保存: " << path << std::endl;
            }
        }

        // ---- 周期性刷新：小地图每 0.25s 重绘一次 ----
        minimapTimer += dt;
        if (minimapTimer > 0.25f)
        {
            minimapTimer = 0.0f;
            renderer.updateMinimap(scene);
        }

        // ---- 周期性刷新：标题栏 FPS + 相机坐标（每 0.5s）----
        fpsFrames++;
        fpsAcc += dt;
        if (fpsAcc >= 0.5f)
        {
            float fps = (float)fpsFrames / fpsAcc;
            char title[256];
            std::snprintf(title, sizeof(title),
                          "Backrooms | FPS: %.0f | Pos: %.1f, %.1f, %.1f",
                          fps, camera.Position.x, camera.Position.y, camera.Position.z);
            glfwSetWindowTitle(window, title);
            fpsFrames = 0;
            fpsAcc = 0.0f;
        }

        glfwPollEvents();
    }

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
