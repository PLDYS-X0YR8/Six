#include "spch.h"
#include "Viewport.h"
#include "../RenderAPI.h"
#include "Core/Platform/GL/graphicObj/GLViewport.h"

namespace Six {
	SViewport* SViewport::Create(int width, int height) {
		switch (SRenderAPI::GetBackendAPI()) {
		case SRenderAPI::SRenderBackendAPI::OpenGL:return S_GLViewport::Create(width, height);
		}
	}
}