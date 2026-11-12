#pragma once
#include "sixcore.h"
#include <filesystem>
#include <glm/glm.hpp>

namespace Six {
	class SIXAPI STexture {
	public:
		//STexture(unsigned int width, unsigned int height, unsigned int channels, unsigned char* data);
		static STexture* Create(const std::filesystem::path& filepath);
		virtual ~STexture() = 0;
		virtual void Bind(unsigned int slot) const = 0;
		virtual void Unbind() const = 0;
		virtual unsigned int GetID() const { return m_id; }
		virtual unsigned int GetWidth() const { return m_width; }
		virtual unsigned int GetHeight() const { return m_height; }
		virtual unsigned int GetChannels() const { return m_channels; }
		virtual unsigned char* GetData() const { return m_data; }
		// ★ 纯色贴图(generateMaterial 生成的 albedo/metallic/roughness/AO/normal/mask 用这个)
		//   channels: 1 = 灰度(取 color.r) / 3 = RGB / 4 = RGBA(alpha 恒 255)
		static STexture* MakeFromColor(unsigned int width, unsigned int height, unsigned int channels, glm::vec3 color);
	protected:
		unsigned int m_id = 0;
		int m_width = 0;
		int m_height = 0;
		int m_channels = 0;
		// ★ m_data 统一由 new[] 分配, 析构里 delete[] 释放
		unsigned char* m_data = nullptr;
	};
}