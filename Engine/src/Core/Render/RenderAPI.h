#pragma once
#include "sixcore.h"

namespace Six {
	class SRenderAPI {
	public:
		enum class SRenderBackendAPI {
			OpenGL,
			Vulkan
		};
		enum class SRenderMode {
			Solid,      // 实体（默认填充）
			Wireframe,  // 线框
			Points      // 点
		};
	public:
		virtual ~SRenderAPI() = default;
		virtual bool Init() = 0;
		virtual void SetViewport(int x, int y, int width, int height) = 0;
		virtual void SetClearColor(float r, float g, float b, float a) = 0;
		virtual void Clear() = 0;
		virtual void SetRenderMode(SRenderMode mode) = 0;
		static SRenderBackendAPI GetBackendAPI() { return s_backend; }
		static void SetBackendAPI(SRenderBackendAPI api) { s_backend = api; }
		static SRenderAPI* Create();
	private:
		static SRenderBackendAPI s_backend;
	};
}