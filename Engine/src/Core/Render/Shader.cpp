#include "spch.h"
#include "Shader.h"
#include "../Assets/Json.h"
#include "RenderAPI.h"
#include "Core/Platform/GL/GLShader.h"

namespace Six {
	SShader::~SShader() = default;

	// 工厂: 按当前渲染后端创建对应实现(参照 STexture::Create 的写法)
	SShader* SShader::Create(const std::string& vert, const std::string& frag) {
		switch (SRenderAPI::GetBackendAPI()) {
		case SRenderAPI::SRenderBackendAPI::OpenGL: return S_GLShader::Create(vert, frag);
		}
		return nullptr;
	}

	// 空壳工厂: 不编译任何东西(零 GL 调用), 等 Load(path) 喂 vert/frag
	SShader* SShader::Create() {
		switch (SRenderAPI::GetBackendAPI()) {
		case SRenderAPI::SRenderBackendAPI::OpenGL: return S_GLShader::Create();
		}
		return nullptr;
	}

	SAsset* SShader::Load(SPath& path) {
		// ★ json 只在 .cpp 里用, 头文件看不到 json.hpp
		Json js;
		if (!SLoadJS(path, js) || !js.is_object()) {
			std::cerr << "[ShaderAsset] 读不了: " << path.ToString() << std::endl;
			LoadState = SAssetsLoadState::Error;
			return nullptr;
		}
		auto items = js.find("items");
		if (items == js.end() || !items->is_object()) {
			std::cerr << "[ShaderAsset] 缺 items: " << path.ToString() << std::endl;
			LoadState = SAssetsLoadState::Error;
			return nullptr;
		}
		const std::string vertRaw = items->value("vertexShader", std::string());
		const std::string fragRaw = items->value("fragmentShader", std::string());
		if (vertRaw.empty() || fragRaw.empty()) {
			std::cerr << "[ShaderAsset] 缺 vertexShader / fragmentShader: " << path.ToString() << std::endl;
			LoadState = SAssetsLoadState::Error;
			return nullptr;
		}
		// ★ "#Shader/x.vert" -> 引擎内置; "//xxx" -> 项目资源目录
		//   路径语义统一在 SPath 里, 不需要额外的资源引用解析函数
		const std::string vert = SPath(vertRaw).ToString();
		const std::string frag = SPath(fragRaw).ToString();
		if (!Compile(vert, frag)) {
			LoadState = SAssetsLoadState::Error;
			return nullptr;
		}
		LoadState = SAssetsLoadState::Loaded;
		return this;
	}
}
