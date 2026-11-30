#include "Renderer.h"

#include "Scene.h"
#include "Shader.h"
#include "TextureGen.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <vector>

#include <glm/gtc/matrix_transform.hpp>

namespace
{
    struct GpuLight
    {
        glm::vec3 pos;
        glm::vec3 color;
        float power;
    };
}

GLuint Renderer::makeTexture(const unsigned char* px, int w, int h)
{
    GLuint id = 0;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D, 0);
    return id;
}

bool Renderer::init(const std::string& shaderDir)
{
    std::string vPath = shaderDir + "/world.vert";
    std::string fPath = shaderDir + "/world.frag";
    worldShader = new Shader(vPath.c_str(), fPath.c_str());

    GLint ok = 0;
    glGetProgramiv(worldShader->ID, GL_LINK_STATUS, &ok);
    if (!ok)
    {
        std::cout << "world shader 链接失败，请检查 shaders 目录" << std::endl;
        return false;
    }

    std::string hvPath = shaderDir + "/hud.vert";
    std::string hfPath = shaderDir + "/hud.frag";
    hudShader = new Shader(hvPath.c_str(), hfPath.c_str());
    glGetProgramiv(hudShader->ID, GL_LINK_STATUS, &ok);
    if (!ok)
    {
        std::cout << "hud shader 链接失败，请检查 shaders 目录" << std::endl;
        return false;
    }

    // ---- 程序化贴图（全部由算法生成，工程里没有任何图片文件）----
    ImageData wall = makeWallpaper(256, 1337u);
    ImageData carpet = makeCarpet(256, 7331u);
    ImageData ceil = makeCeiling(256, 4242u);
    ImageData panel = makeLightPanel(128);
    ImageData exit = makeExitSign(128);

    texWall = makeTexture(wall.px.data(), wall.w, wall.h);
    texCarpet = makeTexture(carpet.px.data(), carpet.w, carpet.h);
    texCeil = makeTexture(ceil.px.data(), ceil.w, ceil.h);
    texPanel = makeTexture(panel.px.data(), panel.w, panel.h);
    texExit = makeTexture(exit.px.data(), exit.w, exit.h);

    unsigned char white[4] = { 255, 255, 255, 255 };
    texWhite = makeTexture(white, 1, 1);

    // ---- 世界 VAO ----
    glGenVertexArrays(1, &vaoWorld);
    glGenBuffers(1, &vboWorld);
    glBindVertexArray(vaoWorld);
    glBindBuffer(GL_ARRAY_BUFFER, vboWorld);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, pos));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, normal));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, uv));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, mat));
    glBindVertexArray(0);

    // ---- HUD 单位四边形 ----
    float quad[] = {
        0.0f, 0.0f, 0.0f, 0.0f,
        1.0f, 0.0f, 1.0f, 0.0f,
        1.0f, 1.0f, 1.0f, 1.0f,
        0.0f, 0.0f, 0.0f, 0.0f,
        1.0f, 1.0f, 1.0f, 1.0f,
        0.0f, 1.0f, 0.0f, 1.0f
    };
    glGenVertexArrays(1, &vaoHud);
    glGenBuffers(1, &vboHud);
    glBindVertexArray(vaoHud);
    glBindBuffer(GL_ARRAY_BUFFER, vboHud);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
    glBindVertexArray(0);

    // ---- HUD 动态三角形（玩家朝向箭头）----
    glGenVertexArrays(1, &vaoTri);
    glGenBuffers(1, &vboTri);
    glBindVertexArray(vaoTri);
    glBindBuffer(GL_ARRAY_BUFFER, vboTri);
    glBufferData(GL_ARRAY_BUFFER, 6 * sizeof(float), nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glBindVertexArray(0);

    // ---- 小地图纹理 ----
    glGenTextures(1, &texMini);
    glBindTexture(GL_TEXTURE_2D, texMini);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glBindTexture(GL_TEXTURE_2D, 0);

    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    return true;
}

void Renderer::uploadWorld(const Scene& scene)
{
    std::vector<Vertex> all;
    int offset = 0;
    for (int m = 0; m < 6; ++m)
    {
        firstOffset[m] = offset;
        vertCount[m] = (int)scene.matVerts[m].size();
        offset += vertCount[m];
    }
    all.reserve(offset);
    for (int m = 0; m < 6; ++m)
        all.insert(all.end(), scene.matVerts[m].begin(), scene.matVerts[m].end());

    glBindBuffer(GL_ARRAY_BUFFER, vboWorld);
    glBufferData(GL_ARRAY_BUFFER, all.size() * sizeof(Vertex), all.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void Renderer::updateMinimap(const Scene& scene)
{
    std::vector<unsigned char> rgba;
    scene.buildMinimapRGBA(rgba);
    glBindTexture(GL_TEXTURE_2D, texMini);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, scene.W, scene.H, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    glBindTexture(GL_TEXTURE_2D, 0);
}

void Renderer::drawWorld(const Scene& scene,
                         const glm::mat4& view, const glm::mat4& proj,
                         const glm::vec3& camPos, float time, float silhouetteAlpha)
{
    // ---- 取离相机最近的 16 盏灯上传给着色器 ----
    std::vector<std::pair<float, int>> order;
    order.reserve(scene.lights.size());
    for (int i = 0; i < (int)scene.lights.size(); ++i)
        order.push_back({ glm::length(scene.lights[i].pos - camPos), i });

    const int MAXL = 16;
    int count = (int)std::min<size_t>(MAXL, order.size());
    if (count > 0)
        std::partial_sort(order.begin(), order.begin() + count, order.end());

    std::vector<glm::vec3> lpos, lcol;
    std::vector<float> lpow;
    for (int i = 0; i < count; ++i)
    {
        const PointLight& L = scene.lights[order[i].second];
        // 荧光灯呼吸/轻微闪烁：幅度小、速度慢，不做全屏强闪
        float p = L.power * (1.0f - L.flicker * (0.5f + 0.5f * std::sin(time * L.speed + L.phase)));
        float spike = std::pow(std::max(0.0f, std::sin(time * L.speed * 5.7f + L.phase * 2.0f)), 6.0f);
        p *= (1.0f - 0.22f * L.flicker * spike);
        lpos.push_back(L.pos);
        lcol.push_back(L.color);
        lpow.push_back(p);
    }

    worldShader->use();
    glm::mat4 model(1.0f);
    worldShader->setMat4("uModel", model);
    worldShader->setMat4("uView", view);
    worldShader->setMat4("uProj", proj);
    worldShader->setVec3("uViewPos", camPos);
    worldShader->setFloat("uAmbient", 0.16f);
    worldShader->setVec3("uFogColor", glm::vec3(0.052f, 0.047f, 0.038f));
    worldShader->setFloat("uFogDensity", 0.036f);
    worldShader->setFloat("uTime", time);
    worldShader->setInt("uLightCount", count);

    if (count > 0)
    {
        GLuint prog = worldShader->ID;
        glUniform3fv(glGetUniformLocation(prog, "uLightPos"), count, &lpos[0][0]);
        glUniform3fv(glGetUniformLocation(prog, "uLightColor"), count, &lcol[0][0]);
        glUniform1fv(glGetUniformLocation(prog, "uLightPower"), count, lpow.data());
    }

    // ---- 贴图 ----
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, texWall);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, texCarpet);
    glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, texCeil);
    glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D, texPanel);
    glActiveTexture(GL_TEXTURE4); glBindTexture(GL_TEXTURE_2D, texExit);
    worldShader->setInt("uTexWall", 0);
    worldShader->setInt("uTexCarpet", 1);
    worldShader->setInt("uTexCeil", 2);
    worldShader->setInt("uTexPanel", 3);
    worldShader->setInt("uTexExit", 4);

    glBindVertexArray(vaoWorld);
    for (int m = 0; m < 6; ++m)
    {
        if (vertCount[m] == 0) continue;
        if (m == MAT_SILHOUETTE)
        {
            // 剪影用半透明混色，越靠近越淡，属于"看起来像人形的影子"而非惊吓
            worldShader->setFloat("uAlpha", silhouetteAlpha);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glDepthMask(GL_FALSE);
            glDrawArrays(GL_TRIANGLES, firstOffset[m], vertCount[m]);
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
        }
        else
        {
            worldShader->setFloat("uAlpha", 1.0f);
            glDrawArrays(GL_TRIANGLES, firstOffset[m], vertCount[m]);
        }
    }
    glBindVertexArray(0);
}

void Renderer::drawHUD(int fbW, int fbH, const Scene& scene,
                       const glm::vec3& camPos, float yawDeg)
{
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    hudShader->use();
    glm::mat4 ortho = glm::ortho(0.0f, (float)fbW, (float)fbH, 0.0f, -1.0f, 1.0f);
    hudShader->setMat4("uProj", ortho);

    auto drawQuad = [&](float x, float y, float w, float h, glm::vec4 tint, int mode, GLuint tex)
    {
        hudShader->setVec4("uRect", x, y, w, h);
        hudShader->setVec4("uTint", tint);
        hudShader->setInt("uMode", mode);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, tex);
        hudShader->setInt("uTex", 0);
        glBindVertexArray(vaoHud);
        glDrawArrays(GL_TRIANGLES, 0, 6);
    };

    // 1) 暗角
    drawQuad(0.0f, 0.0f, (float)fbW, (float)fbH, glm::vec4(1.0f), 2, texWhite);

    // 2) 右上角小地图
    float s = 200.0f * (float)fbH / 720.0f;
    float margin = 18.0f * (float)fbH / 720.0f;
    float mx = (float)fbW - s - margin;
    float my = margin;

    drawQuad(mx - 4.0f, my - 4.0f, s + 8.0f, s + 8.0f, glm::vec4(0.03f, 0.03f, 0.03f, 0.72f), 1, texWhite);
    drawQuad(mx, my, s, s, glm::vec4(1.0f, 1.0f, 1.0f, 0.96f), 0, texMini);

    // 3) 玩家朝向箭头
    float mapW = (float)scene.W * scene.cellSize;
    float mapH = (float)scene.H * scene.cellSize;
    float px = mx + (camPos.x / mapW) * s;
    float py = my + (camPos.z / mapH) * s;
    float yaw = glm::radians(yawDeg);
    float dx = std::cos(yaw), dy = std::sin(yaw);
    float nx = -dy, ny = dx;
    float len = 7.0f * (float)fbH / 720.0f;
    float wid = 4.2f * (float)fbH / 720.0f;

    float tri[6] = {
        px + dx * len,            py + dy * len,
        px - dx * len * 0.55f + nx * wid, py - dy * len * 0.55f + ny * wid,
        px - dx * len * 0.55f - nx * wid, py - dy * len * 0.55f - ny * wid
    };
    hudShader->setVec4("uRect", 0.0f, 0.0f, 1.0f, 1.0f);
    hudShader->setVec4("uTint", glm::vec4(0.95f, 0.25f, 0.20f, 1.0f));
    hudShader->setInt("uMode", 1);
    glBindVertexArray(vaoTri);
    glBindBuffer(GL_ARRAY_BUFFER, vboTri);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(tri), tri);
    glDrawArrays(GL_TRIANGLES, 0, 3);

    // 4) 准星（很淡的一个点）
    float dot = 3.0f * (float)fbH / 720.0f;
    drawQuad((float)fbW * 0.5f - dot * 0.5f, (float)fbH * 0.5f - dot * 0.5f, dot, dot,
             glm::vec4(1.0f, 1.0f, 1.0f, 0.22f), 1, texWhite);

    glBindVertexArray(0);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
}
