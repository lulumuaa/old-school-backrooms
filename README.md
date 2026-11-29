# 旧教学楼后室

用 C++ 和 OpenGL 制作的第一人称低恐场景。探索随机路线、空教室和连接两层的缓坡。二楼一端通往榻榻米房间，另一端通往有灯雾的天台。

[项目说明与场景截图](项目说明.docx)

## 运行

1. 在 Windows 上安装 Visual Studio 2022 的「使用 C++ 的桌面开发」工作负载。
2. 打开 CorridorPractice.sln，选择 Debug 和 x64。
3. 将 CorridorPractice 设为启动项目，按 Ctrl + F5 运行。

仓库中的 OpenGL 目录随项目提供 GLFW、GLAD 和 GLM 依赖。调试工作目录使用项目文件所在目录，程序在运行时从 shaders 文件夹读取着色器。

WASD 移动，鼠标转动视角，Esc 退出。
