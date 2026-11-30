#pragma once

#include <glad/glad.h>
#include <glm/glm.hpp>
#include <string>

class Scene;
class Shader;

// 负责所有 GPU 资源与绘制：世界几何、程序化贴图、小地图、暗角
class Renderer
{
public:
    bool init(const std::string& shaderDir);
    void uploadWorld(const Scene& scene);
    void updateMinimap(const Scene& scene);

    void drawWorld(const Scene& scene,
                   const glm::mat4& view, const glm::mat4& proj,
                   const glm::vec3& camPos, float time, float silhouetteAlpha);

    // 右上角俯视小地图 + 玩家朝向箭头 + 屏幕暗角
    void drawHUD(int fbW, int fbH, const Scene& scene,
                 const glm::vec3& camPos, float yawDeg);

private:
    Shader* worldShader = nullptr;
    Shader* hudShader = nullptr;

    GLuint vaoWorld = 0, vboWorld = 0;
    GLuint vaoHud = 0, vboHud = 0;
    GLuint vaoTri = 0, vboTri = 0;
    GLuint texWall = 0, texCarpet = 0, texCeil = 0, texPanel = 0, texExit = 0, texWhite = 0;
    GLuint texMini = 0;

    int firstOffset[6] = { 0, 0, 0, 0, 0, 0 };
    int vertCount[6] = { 0, 0, 0, 0, 0, 0 };

    GLuint makeTexture(const unsigned char* px, int w, int h);
};
