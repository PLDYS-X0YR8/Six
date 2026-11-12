#include "spch.h"
#include "RenderAPI.h"
#include "GraphicsContext.h"
#include "Core/Platform/GL/GLContext.h"
//#include "VK/VKContext.h"

namespace Six {
	SGraphicsContext* SGraphicsContext::Create(GLFWwindow* window) {
		switch (SRenderAPI::GetBackendAPI()) {
		case SRenderAPI::SRenderBackendAPI::OpenGL:return new S_GLContext(window);
		//case SRenderAPI::SRenderBackendAPI::Vulkan:return new S_VKContext(window);
		}
		return nullptr;
	}
}