# -*- coding: utf-8 -*-
import os
from docx import Document
from docx.shared import Pt, Cm
from docx.enum.text import WD_ALIGN_PARAGRAPH
from docx.oxml.ns import qn

BASE = r"D:\OpenGL\Backrooms"
SHOTS = os.path.join(BASE, "screenshots")

doc = Document()
style = doc.styles["Normal"]
style.font.name = "宋体"
style.font.size = Pt(10.5)
style.element.rPr.rFonts.set(qn("w:eastAsia"), "宋体")


def para(text, bold=False, size=10.5, align=None, space_after=6):
    p = doc.add_paragraph()
    run = p.add_run(text)
    run.font.size = Pt(size)
    run.bold = bold
    run.font.name = "宋体"
    run._element.rPr.rFonts.set(qn("w:eastAsia"), "宋体")
    p.paragraph_format.space_after = Pt(space_after)
    p.paragraph_format.line_spacing = 1.35
    if align:
        p.alignment = align
    return p


def h(text, level=1):
    p = doc.add_heading(text, level=level)
    for r in p.runs:
        r.font.name = "黑体"
        r._element.rPr.rFonts.set(qn("w:eastAsia"), "黑体")
        r.font.size = Pt(14 if level == 1 else 12)
        r.font.color.rgb = None
    p.paragraph_format.space_before = Pt(10)
    p.paragraph_format.space_after = Pt(6)
    return p


# ---------- 封面 ----------
para("计算机图形图像处理 上机作业", bold=True, size=12, align=WD_ALIGN_PARAGRAPH.CENTER, space_after=18)
para("低恐后室（Backrooms）第一人称场景", bold=True, size=20, align=WD_ALIGN_PARAGRAPH.CENTER, space_after=10)
para("—— 项目说明文档", size=12, align=WD_ALIGN_PARAGRAPH.CENTER, space_after=28)
para("姓名：____________    学号：____________    班级：____________",
     size=10.5, align=WD_ALIGN_PARAGRAPH.CENTER, space_after=4)
para("提交日期：2026 年 11 月", size=10.5, align=WD_ALIGN_PARAGRAPH.CENTER, space_after=6)

# ---------- 一 ----------
h("一、项目概况")
para("本项目使用 C++ 与 OpenGL 3.3 Core Profile 实现一个可自由行走的后室（Backrooms）场景，"
     "开发环境为 Visual Studio 2022 + GLFW 3.4 + GLAD + GLM，未使用任何游戏引擎，也未使用 assimp 等外部模型加载库。")
para("每次启动程序都会以随机种子重新生成一张 25×25 单元的迷宫式空间（单元 3.2 m，约 80 m×80 m），"
     "包含长直走廊、转角、岔口和上下坡。玩家以第一人称视角在其中探索，全部几何与纹理均在运行时由代码生成，"
     "磁盘上不存在任何图片、模型、贴图或音频素材。")

para("操作方式：W / A / S / D 前后左右移动，鼠标移动转动视角，Shift 加速，F2 保存截图，Esc 退出。")
para("编译运行：用 Visual Studio 2022 打开 Backrooms.sln，选择 x64 配置编译（Debug 或 Release），"
     "在 D:\\OpenGL\\Backrooms 目录下运行 bin\\Debug\\Backrooms.exe；也可执行 "
     "Backrooms.exe --shots --seed 20261128 --out screenshots 直接批量输出场景截图。")

# ---------- 二 ----------
h("二、硬性约束的落实")
items = [
    ("技术栈", "C++ + OpenGL 3.3 + GLFW + GLAD + GLM，自建 VS 工程，未使用 Unity / Unreal / Godot 等引擎，未使用 assimp。"),
    ("着色器", "顶点与片元着色器为磁盘上的独立文件 shaders/world.vert、world.frag、hud.vert、hud.frag，运行时读取源码并编译链接，没有任何内联 GLSL 字符串。"),
    ("几何与贴图", "墙体、地面、天花板、灯罩、出口牌全部由代码生成顶点数据；墙纸、地毯、矿棉板、灯罩网格、出口牌等纹理由 TextureGen 在启动时逐像素算法生成。项目中不含任何图片或模型文件。"),
    ("随机布局", "每次启动按随机种子重建迷宫，保证出现长直走廊（本次 22 条）、多个转角、至少 1 个岔口（本次 50 个），并强制包含上坡、下坡与平地三种地面。"),
    ("空间连通", "迷宫由深度优先搜索生成后再做 24% 的“编织”开洞，全图可通行单元连通，不存在与外界断开的孤岛。"),
    ("不掉出不穿透", "相机高度始终锁定为脚下地面高度 + 1.62 m，地面与天花板由同一高度场推导，因此不会掉出地面、不会穿过天花板、不会进入几何体内部。"),
    ("碰撞", "移动前用 canStand 检查目标点周围 0.32 m 余量内是否有墙体，采用分轴滑动处理，贴墙行走时沿墙滑行而不穿模。"),
    ("光照", "场景中 47 个点光源全部布置在荧光灯灯罩所在的天花板位置，按 1/(1+0.30d+0.09d²) 随距离衰减，每个像素取最近 16 盏计算。"),
    ("雾", "使用指数平方雾 exp(-(density·d)²)，density = 0.036，雾色与墙纸色调一致，用于压暗远景并隐藏地图边界。"),
    ("窗口标题", "标题栏每 0.5 秒刷新一次，显示 “Backrooms | FPS: 60 | Pos: x, y, z”，实测可正常更新。"),
    ("小地图", "窗口右上角绘制俯视小地图，每 0.25 秒重绘一次，以红点标出玩家位置与朝向，并显示出口与剪影所在的房间。"),
    ("内容限制", "全场景无突然全屏强闪、无血腥与肢体内容，恐怖强度控制在“不安但不惊吓”的低恐范围。"),
]
for name, text in items:
    p = doc.add_paragraph(style="List Bullet")
    r1 = p.add_run(name + "：")
    r1.bold = True
    r1.font.size = Pt(10.5)
    r2 = p.add_run(text)
    r2.font.size = Pt(10.5)
    for r in (r1, r2):
        r.font.name = "宋体"
        r._element.rPr.rFonts.set(qn("w:eastAsia"), "宋体")
    p.paragraph_format.line_spacing = 1.3
    p.paragraph_format.space_after = Pt(3)

# ---------- 三 ----------
h("三、氛围设计及设计意图")
mood = [
    ("1. 荧光灯的低频闪烁",
     "每盏灯的亮度在 0.9～1.0 之间以不同相位缓慢起伏，偶尔出现一次极短的暗降。设计意图是制造“这套照明系统已经老旧、随时可能熄灭”的预感，"
     "频率刻意压得很低，让玩家在余光里察觉而不是被突然刺激。"),
    ("2. 视觉上高度重复的墙面",
     "墙纸使用竖向接缝加不规则污渍，地毯是细密纤维加湿斑，天花板是方格矿棉板加霉点。设计意图是让走廊在视觉上难以区分，"
     "玩家转过几次弯后失去方向感，必须依赖小地图才能确认位置。"),
    ("3. 雾与视线截断",
     "雾色与墙纸同为暖黄，浓度足够让二十米外的景物只剩轮廓。设计意图是压缩可视距离，让走廊尽头始终是“看不清楚的黄”，"
     "既隐藏地图边界，也让空间显得比实际更大。"),
    ("4. 红色的安全出口牌",
     "出口牌以自发光方式渲染，亮度缓慢呼吸。设计意图是在整片暖黄中放一个唯一的红色信号，作为视觉锚点，"
     "同时暗示“有出口但未必通向你”的不确定性。"),
    ("5. 死胡同里的人形剪影",
     "在地图最深处的一个封闭房间里放置一个纯黑、无细节的人形剪影，9 米内几乎不可见，17 米外才完整显形，且不做任何动作。"
     "设计意图是用“静止的、无法确认的东西”代替追逐与惊吓，保持在低恐强度，同时给探索一个终点。"),
    ("6. 暗角与低照度",
     "屏幕四周加入轻微暗角，环境光底子压到 0.16，只有灯下 3～4 米是亮的。设计意图是让玩家的注意力被灯带牵引，"
     "走廊之间的黑暗成为需要主动走进去的部分。"),
    ("7. 上下坡带来的地面倾斜",
     "地面高度由周围可通行单元的高度平均得到，相邻区域高差 0.6 m，形成缓坡。设计意图是打破“完全水平”的错觉，"
     "上坡时视野被地面挤窄、下坡时突然看远，制造轻微的失衡感。"),
]
for title, body in mood:
    para(title, bold=True, space_after=2)
    para(body, space_after=8)

# ---------- 四 ----------
h("四、场景截图")
para("以下 10 张截图覆盖不同区域与光照条件，均由程序 --shots 模式在同一随机地图（种子 20261128）中自动取景输出，未做后期处理。")

shots = [
    ("01_lamp_fixture.png", "灯罩特写：荧光灯灯罩为自发光材质，亮度与最近光源功率联动，四周墙面被照出明显的衰减梯度。"),
    ("02_lit_corridor.png", "有灯走廊：灯下 3～4 米是场景中最亮的区域，可以看到墙纸接缝、污渍与地毯纤维，远处被雾逐渐吞没。"),
    ("03_dark_corridor.png", "无灯走廊：两盏灯之间的暗段，只剩墙纸的暖色被环境光勉强托起，是玩家最容易失去方向感的地方。"),
    ("04_long_corridor.png", "长直走廊：纵深感最强的一段，雾把尽头压成一片暖黄，看不到墙，也看不到终点。"),
    ("05_uphill.png", "上坡段：地面向上抬升，视野被地面挤窄，天花板压低，形成向前的压迫感。"),
    ("06_downhill.png", "下坡段：地面下沉后视野突然打开，远处走廊一层层叠在一起，是典型的“后室式”无限纵深。"),
    ("07_junction.png", "岔口：多条走廊在此交汇，四个方向的墙面几乎一样，是玩家最容易走错的位置。"),
    ("08_exit_sign.png", "安全出口牌：死胡同墙上的红色自发光牌子，红光在天花板上扩散，是整片暖黄中唯一醒目的信号。"),
    ("09_silhouette.png", "人形剪影：走廊尽头站着的人形，纯黑、无面部与细节，与背景完全分离，全程保持静止。"),
    ("10_high_level.png", "高层区域：整体地面抬高后的走廊，天花板更近、灯更低，空间感被明显压缩。"),
]
for fname, cap in shots:
    path = os.path.join(SHOTS, fname)
    if not os.path.exists(path):
        continue
    doc.add_picture(path, width=Cm(15.2))
    doc.paragraphs[-1].alignment = WD_ALIGN_PARAGRAPH.CENTER
    doc.paragraphs[-1].paragraph_format.space_after = Pt(2)
    p = para(cap, size=9.5, align=WD_ALIGN_PARAGRAPH.CENTER, space_after=10)

# ---------- 五 ----------
h("五、项目结构")
lines = [
    "Backrooms.sln / Backrooms.vcxproj —— VS2022 工程（x64，Debug 链接 glfw3.lib，Release 链接 glfw3_release.lib）",
    "src/main.cpp —— 程序入口、窗口与主循环、第一人称相机、碰撞与截图模式",
    "src/Scene.h / Scene.cpp —— 迷宫生成、高度场、灯位布置、连通性检查",
    "src/Renderer.h / Renderer.cpp —— 几何上传、着色器 uniform、光照与雾、HUD 与小地图",
    "src/TextureGen.h / TextureGen.cpp —— 墙纸、地毯、天花板、灯罩、出口牌纹理的程序化生成",
    "src/glad.c —— GLAD 函数加载实现",
    "include/Shader.h、include/Camera.h —— 课程提供的着色器与相机封装",
    "shaders/world.vert、world.frag、hud.vert、hud.frag —— 独立着色器文件，运行时读取",
    "screenshots/ —— 场景截图（png 版）",
]
for line in lines:
    p = doc.add_paragraph(style="List Bullet")
    r = p.add_run(line)
    r.font.size = Pt(10)
    r.font.name = "宋体"
    r._element.rPr.rFonts.set(qn("w:eastAsia"), "宋体")
    p.paragraph_format.space_after = Pt(2)

# ---------- 六 ----------
h("六、提交内容")
para("源码与工程文件已上传至公开代码仓库：https://github.com/jiang2026-cm/backrooms-opengl")
para("仓库内容包含 src、include、shaders 三个源码目录、工程文件、本说明文档与截图，不含编译中间产物。")
para("复现步骤：克隆仓库 → 用 VS2022 打开 Backrooms.sln → 选择 x64 编译 → 在该目录下运行 bin\\Debug\\Backrooms.exe。"
     "依赖的 GLFW、GLAD、GLM 头文件与库已放在 D:\\OpenGL\\include 与 D:\\OpenGL\\libs，工程中已配置好相应路径。")

out = os.path.join(BASE, "docs", "低恐后室-项目说明文档.docx")
doc.save(out)
print("SAVED", out, os.path.getsize(out))
