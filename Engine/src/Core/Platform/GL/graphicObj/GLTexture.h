#pragma once
#include "sixcore.h"
#include "Core/Render/graphicObj/Texture.h"
#include <filesystem>

namespace Six {
	class SIXAPI S_GLTexture:public STexture {
	public:
		S_GLTexture(int width, int height, int channels,unsigned char* data);
		static S_GLTexture* Create(const std::filesystem::path& filepath);
		// ★ 从内存像素创建(data 必须 new[] 出来的, 析构统一 delete[])
		static S_GLTexture* CreateFromData(int width, int height, int channels, unsigned char* data);
		// ★ 纯色贴图(generateMaterial 用)
		static S_GLTexture* MakeFromColor(unsigned int width, unsigned int height, unsigned int channels, glm::vec3 color);
		virtual ~S_GLTexture() override;
		virtual void Bind(unsigned int slot = 0) const override;
		virtual void Unbind() const override;
		virtual unsigned int GetID() const { return m_id; }
		virtual unsigned int GetWidth() const { return m_width; }
		virtual unsigned int GetHeight() const { return m_height; }
		virtual unsigned int GetChannels() const { return m_channels; }
		virtual unsigned char* GetData() const { return m_data; }
	};
}