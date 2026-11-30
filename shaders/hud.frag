#version 330 core
in vec2 vUV;

out vec4 FragColor;

uniform sampler2D uTex;
uniform vec4 uTint;
uniform int uMode;   // 0 = 贴图, 1 = 纯色, 2 = 暗角

void main()
{
    if (uMode == 2)
    {
        // 四周压暗的暗角，压低边缘亮度，制造"被走廊包住"的压迫感
        float d = length((vUV - vec2(0.5)) * vec2(1.0, 0.72));
        float v = smoothstep(0.40, 0.98, d);
        FragColor = vec4(0.0, 0.0, 0.0, v * 0.62);
    }
    else if (uMode == 1)
    {
        FragColor = uTint;
    }
    else
    {
        FragColor = texture(uTex, vUV) * uTint;
    }
}
