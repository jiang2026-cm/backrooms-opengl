#version 330 core
#define MAX_LIGHTS 16

in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUV;
in float vMat;

out vec4 FragColor;

uniform sampler2D uTexWall;
uniform sampler2D uTexCarpet;
uniform sampler2D uTexCeil;
uniform sampler2D uTexPanel;
uniform sampler2D uTexExit;

uniform vec3 uViewPos;
uniform float uAmbient;

uniform int uLightCount;
uniform vec3 uLightPos[MAX_LIGHTS];
uniform vec3 uLightColor[MAX_LIGHTS];
uniform float uLightPower[MAX_LIGHTS];

uniform vec3 uFogColor;
uniform float uFogDensity;

uniform float uTime;
uniform float uAlpha;   // 仅剪影使用（靠近时淡出）

// 材质 0 墙纸 / 1 地毯 / 2 天花板 / 3 灯罩 / 4 剪影 / 5 安全出口牌
vec3 fetchAlbedo(int mat, vec2 uv)
{
    if (mat == 0) return texture(uTexWall, uv).rgb;
    if (mat == 1) return texture(uTexCarpet, uv).rgb;
    if (mat == 2) return texture(uTexCeil, uv).rgb;
    if (mat == 3) return texture(uTexPanel, uv).rgb;
    if (mat == 5) return texture(uTexExit, uv).rgb;
    return vec3(1.0);
}

void main()
{
    int mat = int(vMat + 0.5);
    vec3 albedo = fetchAlbedo(mat, vUV);
    float dist = length(uViewPos - vWorldPos);
    float fogFactor = exp(-pow(uFogDensity * dist, 2.0));

    // ---- 灯罩：自发光。亮度跟随最近的那盏灯的实时功率（所以灯闪时灯罩也闪）----
    if (mat == 3)
    {
        float best = 1e9;
        int idx = 0;
        for (int i = 0; i < uLightCount; ++i)
        {
            float d = length(vWorldPos - uLightPos[i]);
            if (d < best) { best = d; idx = i; }
        }
        float glow = 1.0;
        if (uLightCount > 0) glow = clamp(uLightPower[idx] / 2.6, 0.12, 1.35);
        vec3 c = albedo * vec3(1.0, 0.96, 0.84) * (1.55 + 0.55 * albedo.r) * glow;
        FragColor = vec4(mix(uFogColor, c, fogFactor), 1.0);
        return;
    }

    // ---- 安全出口牌：红色自发光，缓慢呼吸（不是闪烁）----
    if (mat == 5)
    {
        float breathe = 0.75 + 0.25 * sin(uTime * 0.9);
        vec3 c = albedo * vec3(1.0, 0.18, 0.12) * 1.6 * breathe;
        FragColor = vec4(mix(uFogColor, c, fogFactor), 1.0);
        return;
    }

    // ---- 剪影：几乎纯黑的哑光面，只受雾影响 ----
    if (mat == 4)
    {
        vec3 c = vec3(0.012, 0.012, 0.014);
        FragColor = vec4(mix(uFogColor, c, fogFactor), uAlpha);
        return;
    }

    // ---- 普通表面：多个点光源 + 距离衰减 + 雾 ----
    vec3 N = normalize(vNormal);
    vec3 V = normalize(uViewPos - vWorldPos);
    // 天花板紧贴着荧光灯，实际会被灯罩反光照得很亮，这里给一点额外的环境项
    float ambient = (mat == 2) ? uAmbient + 0.30 : uAmbient;
    vec3 lit = albedo * ambient;

    for (int i = 0; i < uLightCount; ++i)
    {
        vec3 toLight = uLightPos[i] - vWorldPos;
        float d = length(toLight);
        vec3 L = toLight / max(d, 0.001);
        // 灯下方近处不至于过曝，远处快速衰减
        float atten = uLightPower[i] / (1.0 + 0.30 * d + 0.09 * d * d);
        float ndl = max(dot(N, L), 0.0);
        lit += albedo * uLightColor[i] * (ndl * atten);

        // 一点粗糙高光，让地毯和墙纸看起来有材质感
        vec3 R = reflect(-V, N);
        float spec = pow(max(dot(R, L), 0.0), 18.0) * 0.06 * atten;
        lit += uLightColor[i] * spec;
    }

    // 屏幕底部轻微压暗，模拟灯光只在天花板上的现实感
    lit *= (0.86 + 0.14 * clamp(N.y * 0.5 + 0.5, 0.0, 1.0));

    FragColor = vec4(mix(uFogColor, lit, fogFactor), 1.0);
}
