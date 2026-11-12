#include "spch.h"
#include "Texture.h"
#include "Core/Render/RenderAPI.h"
#include "Core/Platform/GL/graphicObj/GLTexture.h"

namespace Six {
	STexture::~STexture() = default;

	STexture* STexture::Create(const std::filesystem::path& filepath) {
		switch (SRenderAPI::GetBackendAPI()) {
		case SRenderAPI::SRenderBackendAPI::OpenGL:return S_GLTexture::Create(filepath);
		}
		return nullptr;
	}

	// 纯色贴图: 工厂按当前渲染后端派发(参照 Create 的写法)
	STexture* STexture::MakeFromColor(unsigned int width, unsigned int height, unsigned int channels, glm::vec3 color) {
		switch (SRenderAPI::GetBackendAPI()) {
		case SRenderAPI::SRenderBackendAPI::OpenGL:return S_GLTexture::MakeFromColor(width, height, channels, color);
		}
		return nullptr;
	}
}
