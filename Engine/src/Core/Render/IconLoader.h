#pragma once
#include "spch.h"
#include "Core/Assets/FileSystem.h"

namespace Six {
	// ★ 一张已经解码好的图标: raw RGBA, 长度 = width * height * 4
	//   GLFW 的 glfwSetWindowIcon 只认这个格式(它不认 PNG/ICO 文件)。
	struct SIconImage {
		int width = 0;
		int height = 0;
		std::vector<unsigned char> rgba;
	};

	// 加载图标文件, 支持两类:
	//   ① stb_image 能解的格式(PNG/JPG/BMP/TGA/PSD/GIF/HDR/PNM/PIC) -> 返回 1 张
	//   ② Windows ICO 容器(.ico) -> 展开成 N 张(容器里每个内嵌图一张)
	//
	// ★ 文件自己读(std::ifstream 走宽路径), 不用 stbi_load 的窄路径接口:
	//   stbi_load 内部是 fopen(char*) -> Windows 上按 ANSI 代码页解释,
	//   中文路径会被解错(跟本引擎"路径一律 UTF-8"的约定冲突)。
	// ★ 文件自己读还有一个好处: ICO 容器要先拿到原始字节才能解析目录。
	//
	// ★ 失败时返回空 vector, 并把原因写进 err —— 绝对不要静默失败。
	//   (之前 SetIcon 里加载失败没有 else 分支, 结果窗口图标根本没设上,
	//    而日志里只有"打算加载哪个路径", 一点结果都没有。)
	SIXAPI std::vector<SIconImage> LoadIconFile(const SPath& path, std::string& err);

	// 解析 ICO 容器字节流(单独暴露出来方便测试)
	//   容器里每个内嵌图要么是整张 PNG, 要么是传统 DIB(BITMAPINFOHEADER 家族)。
	SIXAPI std::vector<SIconImage> DecodeIconContainer(const unsigned char* data, size_t size, std::string& err);
}
