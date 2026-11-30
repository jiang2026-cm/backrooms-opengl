# Backrooms（低恐后室）第一人称场景

计算机图形图像处理上机作业：C++ + OpenGL 3.3 + GLFW + GLAD + GLM 实现的第一人称后室场景，无引擎、无外部模型库、无任何图片素材。

## 特性
- 每次启动随机生成 25×25 单元（约 80m×80m）的连通迷宫空间，含长直走廊、转角、岔口与上下坡
- 全部几何由代码生成，墙纸/地毯/天花板/灯罩/出口牌纹理运行时逐像素算法生成
- 独立 .vert/.frag 着色器文件，运行时读取编译
- 47 个与荧光灯位置对应的点光源，按距离衰减；指数平方雾
- 第一人称 WASD + 鼠标视角，带墙体碰撞与分轴滑动，相机高度锁定地面避免穿模
- 标题栏实时显示 FPS 与相机坐标，右上角俯视小地图
- 低恐氛围：荧光灯低频闪烁、死胡同人形剪影、红色出口牌呼吸、暗角、墙面污渍

## 编译
Visual Studio 2022 打开 `Backrooms.sln`，x64 配置编译（Debug / Release 均可）。
依赖头文件与库位于 `D:\OpenGL\include`、`D:\OpenGL\libs`，工程已配置。

## 运行
```
cd D:\OpenGL\Backrooms
bin\Debug\Backrooms.exe
```
操作：W/A/S/D 移动，鼠标转视角，Shift 加速，F2 截图，Esc 退出。

批量截图模式：
```
bin\Debug\Backrooms.exe --shots --seed 20261128 --out screenshots
```

## 目录
```
src/        main.cpp Scene.cpp Renderer.cpp TextureGen.cpp glad.c
include/    Shader.h Camera.h
shaders/    world.vert world.frag hud.vert hud.frag
docs/       项目说明文档.docx
screenshots/ 场景截图
```
