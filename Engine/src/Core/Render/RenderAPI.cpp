#include "spch.h"
#include "RenderAPI.h"
#include "Core/Platform/GL/GLRenderAPI.h"
//#include "VK/VKRenderAPI.h"
//#include "DX/DXRenderAPI.h"

namespace Six {
	SRenderAPI::SRenderBackendAPI SRenderAPI::s_backend = SRenderAPI::SRenderBackendAPI::OpenGL;
	SRenderAPI* SRenderAPI::Create() {
		switch (s_backend) {
		case SRenderBackendAPI::OpenGL:return new S_GLRenderAPI();
		//case SRenderBackendAPI::Vulkan:return new S_VKRenderAPI();
		//case SRenderBackendAPI::DirectX:return new S_DXRenderAPI();
		}
		return nullptr;
	}
}