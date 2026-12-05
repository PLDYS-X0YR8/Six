#include "spch.h"
#include "GLTexture.h"
#include <glad/glad.h>
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>
#include <cstring>
#include <vector>
#include <cstdio>
#include <algorithm>

namespace Six {
	S_GLTexture::S_GLTexture(int width, int height, int channels, unsigned char* data) {
		m_width = width;
		m_height = height;
		m_channels = channels;
		m_data = data;
		GLenum format = (m_channels == 4) ? GL_RGBA :
			(m_channels == 3) ? GL_RGB :
			(m_channels == 1) ? GL_RED : GL_RGB;
		glGenTextures(1, &m_id);
		glBindTexture(GL_TEXTURE_2D, m_id);

		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
		glTexImage2D(GL_TEXTURE_2D, 0, format,
			m_width, m_height, 0,
			format, GL_UNSIGNED_BYTE, m_data);
		glGenerateMipmap(GL_TEXTURE_2D);

		glBindTexture(GL_TEXTURE_2D, 0);
	}
	S_GLTexture* S_GLTexture::Create(const std::filesystem::path& filepath) {
		int w, h, c;
		unsigned char* data = nullptr;
        // ★ stbi_load 只吃窄路径(char*) -> 内部 fopen 按 ANSI 代码页解释,
        //   中文路径打不开。这里用 _wfopen 拿 FILE* 再交给 stbi_load_from_file,
        //   彻底绕开编码问题(Windows 的 ifstream/ofstream 也是这个道理)。
    #if defined(_WIN32)
        FILE* fp = nullptr;
        const std::wstring wpath = filepath.wstring();
        if (!wpath.empty() && _wfopen_s(&fp, wpath.c_str(), L"rb") != 0) fp = nullptr;
        if (fp) {
            data = stbi_load_from_file(fp, &w, &h, &c, 0);
            fclose(fp);
        }
    #else
        data = stbi_load(filepath.string().c_str(), &w, &h, &c, 0);
    #endif
		if (!data) return nullptr;

		// Flip Y in-place: PNG row 0 is top, GL texture row 0 is bottom.
		// stbi_set_flip_vertically_on_load doesn't reliably kick in across all TU/link
		// paths, so we flip explicitly here.
		const int stride = w * c;
		std::vector<unsigned char> tmp(stride);
		for (int y = 0; y < h / 2; ++y) {
			unsigned char* top = data + y * stride;
			unsigned char* bot = data + (h - 1 - y) * stride;
			std::memcpy(tmp.data(), top, stride);
			std::memcpy(top, bot, stride);
			std::memcpy(bot, tmp.data(), stride);
		}

		// ★ stbi_load 用的是 malloc, 不能 delete[] —— 拷进 new[] 缓冲, 统一由析构释放
		const size_t bytes = (size_t)w * (size_t)h * (size_t)c;
		auto* owned = new unsigned char[bytes];
		std::memcpy(owned, data, bytes);
		stbi_image_free(data);

		return new S_GLTexture(w, h, c, owned);
	}

	// 从内存像素创建: data 必须是 new[] 出来的(析构里统一 delete[])
	S_GLTexture* S_GLTexture::CreateFromData(int width, int height, int channels, unsigned char* data) {
		if (!data) return nullptr;
		return new S_GLTexture(width, height, channels, data);
	}

	// 纯色贴图: 每个像素填同一个颜色
	S_GLTexture* S_GLTexture::MakeFromColor(unsigned int width, unsigned int height, unsigned int channels, glm::vec3 color) {
		if (width == 0 || height == 0) return nullptr;
		// 只认 1 / 3 / 4 通道, 其它一律当 4 通道
		if (channels != 1 && channels != 3 && channels != 4) channels = 4;

		const auto to8 = [](float v) -> unsigned char {
			return (unsigned char)(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f);
		};
		const unsigned char r = to8(color.r);
		const unsigned char g = to8(color.g);
		const unsigned char b = to8(color.b);

		const size_t bytes = (size_t)width * (size_t)height * (size_t)channels;
		auto* data = new unsigned char[bytes];
		for (size_t i = 0; i < bytes; i += channels) {
			if (channels == 1) {
				// ★ 单通道 = 灰度, 取 r (shader 端也是读 .r; 调用方传 vec3(v,v,v))
				data[i] = r;
			} else {
				data[i] = r;
				data[i + 1] = g;
				data[i + 2] = b;
				if (channels == 4) data[i + 3] = 255;   // ★ 签名是 vec3 没有 alpha -> 恒不透明
			}
		}
		return new S_GLTexture((int)width, (int)height, (int)channels, data);
	}

	S_GLTexture::~S_GLTexture() {
		if (m_id) glDeleteTextures(1, &m_id);
		// ★ m_data 以前从来没释放过 —— 每张贴图都漏一整块像素内存。
		//   现在约定: m_data 一律 new[] 出来的, 这里 delete[]。
		delete[] m_data;
		m_data = nullptr;
	}
	void S_GLTexture::Bind(unsigned int slot) const {
		glActiveTexture(GL_TEXTURE0 + slot);
		glBindTexture(GL_TEXTURE_2D, m_id);
	}
	void S_GLTexture::Unbind() const {
		glBindTexture(GL_TEXTURE_2D, 0);
	}
}