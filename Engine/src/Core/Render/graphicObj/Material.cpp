#include "spch.h"
#include "../../Log.h"
#include "Material.h"
#include "TextureCache.h"
#include "../../Assets/Json.h"
#include "Core/Assets/FileSystem.h"
#include <algorithm>

namespace Six {
	std::shared_ptr<SMaterial> SMaterial::Create() {
		auto mat = std::make_shared<SMaterial>();
		mat->Type = SAssetsType::Material;
		mat->LoadState = SAssetsLoadState::Unloaded;
		return mat;
	}

	SAsset* SMaterial::Load(SPath& path) {
		// ★ json 只在 .cpp 里用
		Json js;
		if (!SLoadJS(path, js) || !js.is_object()) {
			SIX_ERROR(std::string("[MaterialAsset] 读不了: ") + path.ToString(), "Material");
			LoadState = SAssetsLoadState::Error;
			return nullptr;
		}
		auto items = js.find("items");
		if (items == js.end() || !items->is_object()) {
			SIX_ERROR(std::string("[MaterialAsset] 缺 items: ") + path.ToString(), "Material");
			LoadState = SAssetsLoadState::Error;
			return nullptr;
		}
		// ---- shader: 指向另一个资产文件 ----
		const std::string shaderRef = items->value("shader", std::string());
		if (!shaderRef.empty()) {
			auto& mgr = SAssetsManager::GetInstance();
			// ★ "//xxx" -> 项目资源目录; "#xxx" -> 引擎内置 (语义在 SPath 里)
			const SPath sp(shaderRef);
			const auto handle = mgr.LoadAsset(sp);
			auto sh = mgr.GetAssetAs<SShader>(handle.uuid);
			if (!sh) {
				SIX_ERROR(std::string("[MaterialAsset] shader 资产加载失败: ") + shaderRef, "Material");
				LoadState = SAssetsLoadState::Error;
				return nullptr;
			}
			shader = std::move(sh);
		}

		// ---- 贴图: 直接是路径(不是资产引用) ----
		auto loadTex = [&](const char* key) -> std::shared_ptr<STexture> {
			const std::string raw = items->value(key, std::string());
			if (raw.empty()) return nullptr;
			const SPath tp(raw);
			if (!tp.Exists()) {
				SIX_ERROR(std::string("[MaterialAsset] 贴图不存在: ") + raw, "Material");
				return nullptr;
			}
			return std::shared_ptr<STexture>(STexture::Create(tp.ToPath()));
		};
		albedo     = loadTex("albedo");
		normal     = loadTex("normal");
		metallic   = loadTex("metallic");
		roughness  = loadTex("roughness");
		AO         = loadTex("AO");
		height     = loadTex("height");
		detailMask = loadTex("detailMask");

		// ---- 标量 ----
		metallicFactor  = items->value("metallicFactor", 1.0f);
		roughnessFactor = items->value("roughnessFactor", 1.0f);
		normalScale     = items->value("normalScale", 1.0f);
		aoStrength      = items->value("aoStrength", 1.0f);

		// ---- uv ----
		if (items->contains("uvScale")) {
			const auto& a = (*items)["uvScale"];
			if (a.is_array() && a.size() >= 2)
				uvScale = glm::vec2(a[0].get<float>(), a[1].get<float>());
		}
		if (items->contains("uvOffset")) {
			const auto& a = (*items)["uvOffset"];
			if (a.is_array() && a.size() >= 2)
				uvOffset = glm::vec2(a[0].get<float>(), a[1].get<float>());
		}

		LoadState = SAssetsLoadState::Loaded;
		return this;
	}

	void SMaterial::Bind() {
		if (!shader)
		{
			return;
		}
		auto bindTex = [&](const char* name, const std::shared_ptr<STexture>& tex, int slot) {
			if (!tex) return;
			shader->SetUniform(name, tex.get(), slot);
			};
		shader->Bind();
		bindTex("uAlbedo", albedo, 0);
		bindTex("uNormal", normal, 1);
		bindTex("uMetallic", metallic, 2);
		bindTex("uRoughness", roughness, 3);
		bindTex("uAO", AO, 4);
		bindTex("uHeight", height, 5);
		bindTex("uMask", detailMask, 6);
	}
	void SMaterial::Unbind() {
		// ★ 补空检查: 原来这里直接 shader->Unbind(), shader 为空就是崩
		if (!shader) return;
		shader->Unbind();
	}

	SMaterial::~SMaterial() {
		Unbind();
		// ★ 不再 delete shader / 贴图 —— shared_ptr 负责。
		//   材质被多个 entity 共用时不会 double free。
	}

	std::shared_ptr<SMaterial> SMaterial::MakeDefault(const std::shared_ptr<SShader>& shader)
	{
		auto albedo = std::shared_ptr<STexture>(Six::STexture::Create((Six::SGetEngineDllDir() / "builtins" / "Texture" / "DefaultTexture.png").string()));
		auto normal = std::shared_ptr<STexture>(Six::STexture::Create((Six::SGetEngineDllDir() / "builtins" / "Texture" / "DefaultNormal.png").string()));
		auto metallic = std::shared_ptr<STexture>(Six::STexture::Create((Six::SGetEngineDllDir() / "builtins" / "Texture" / "DefaultMetallic.png").string()));
		auto roughness = std::shared_ptr<STexture>(Six::STexture::Create((Six::SGetEngineDllDir() / "builtins" / "Texture" / "DefaultRoughness.png").string()));
		auto ao = std::shared_ptr<STexture>(Six::STexture::Create((Six::SGetEngineDllDir() / "builtins" / "Texture" / "DefaultAO.png").string()));
		auto height = std::shared_ptr<STexture>(Six::STexture::Create((Six::SGetEngineDllDir() / "builtins" / "Texture" / "DefaultHeight.png").string()));
		auto mask = std::shared_ptr<STexture>(Six::STexture::Create((Six::SGetEngineDllDir() / "builtins" / "Texture" / "DefaultMask.png").string()));
		auto material = std::make_shared<Six::SMaterial>();
		material->shader = shader;
		material->albedo = albedo;
		material->normal = normal;
		material->metallic = metallic;
		material->roughness = roughness;
		material->AO = ao;
		material->height = height;
		material->detailMask = mask;
		return material;
	}

	// 无参重载: 引擎默认 shader + 7 张默认贴图
	std::shared_ptr<SMaterial> SMaterial::MakeDefault() {
		// ★ "#Shader/xxx" -> 引擎内置 (语义在 SPath 里)
		//   SShader::Create 收的是【真实路径字符串】, 不会自己解析 # 前缀, 所以这里先解析。
		const std::string vert = SPath("#Shader/DefaultShader.vert").ToString();
		const std::string frag = SPath("#Shader/DefaultShader.frag").ToString();
		auto shader = std::shared_ptr<SShader>(SShader::Create(vert, frag));
		// ★ 光判空指针不够! S_GLShader 编译失败时对象照样存在, 只是 m_id == 0
		//   -> 必须查 IsValid(), 否则拿着一个没编译成功的 shader 静默渲染成啥都不对。
		if (!shader || !shader->IsValid()) {
			SIX_ERROR(std::string("[Material] 默认 shader 创建失败: ") + vert, "Material");
			return nullptr;
		}
		return MakeDefault(shader);
	}

	std::shared_ptr<SMaterial> GenerateMaterialFromModel(const SMaterialParams& params) {
		auto mat = std::make_shared<SMaterial>();
		mat->Type = SAssetsType::Material;
		mat->LoadState = SAssetsLoadState::Loaded;

		// ---- shader: 引擎默认 ----
		const std::string vert = SPath("#Shader/DefaultShader.vert").ToString();
		const std::string frag = SPath("#Shader/DefaultShader.frag").ToString();
		mat->shader = std::shared_ptr<SShader>(SShader::Create(vert, frag));
		// ★ 光判空指针不够! S_GLShader 编译失败时对象照样存在, 只是 m_id == 0
		if (!mat->shader || !mat->shader->IsValid()) {
			SIX_ERROR(std::string("[Material] generateMaterial: 默认 shader 创建失败: ") + vert, "Material");
			return nullptr;
		}

		// ---- 贴图: 全部 1x1 纯色(靠 TextureCache 复用同一张 GL 纹理) ----
		const auto to8 = [](float v) -> unsigned char {
			return (unsigned char)(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f);
		};
		// albedo: baseColor 的 RGB(缺省白)
		const glm::vec4 bc = params.hasBaseColor ? params.baseColor : glm::vec4(1.f);
		mat->albedo = STextureCache::Get().GetOrCreate(to8(bc.r), to8(bc.g), to8(bc.b));
		// ★ mask 必须纯白: DefaultShader.frag 里 albedo = texture(uAlbedo).rgb * texture(uMask).r
		//   不给白 mask 的话 albedo 会被整体调暗。
		mat->detailMask = STextureCache::Get().GetOrCreate(255, 255, 255);
		// metallic / roughness: 灰度贴图(shader 取 .r)
		const float metal = params.hasMetallic ? params.metallic : 0.f;
		const float rough = params.hasRoughness ? params.roughness : 0.5f;
		const unsigned char m8 = to8(metal);
		const unsigned char r8 = to8(rough);
		mat->metallic  = STextureCache::Get().GetOrCreate(m8, m8, m8);
		mat->roughness = STextureCache::Get().GetOrCreate(r8, r8, r8);
		// AO: 纯白(= 1.0, 无遮挡)
		mat->AO = STextureCache::Get().GetOrCreate(255, 255, 255);
		// normal: 平坦法线 (128,128,255) -> shader 解码后是 (0,0,1)
		mat->normal = STextureCache::Get().GetOrCreate(128, 128, 255);
		// height: 不给(shader 没采它)

		// 标量成员同步一份(shader 不读, 但外部代码/编辑器面板可能显示)
		mat->metallicFactor  = metal;
		mat->roughnessFactor = rough;
		return mat;
	}

	std::shared_ptr<SMaterial> ResolveMaterial(bool genMat, const std::string& matRef, const SMaterialParams& params) {
		// 1) generateMaterial 优先级最高
		if (genMat) {
			auto m = GenerateMaterialFromModel(params);
			if (m) return m;
			SIX_WARNING(std::string("[Material] generateMaterial 失败, 退回默认材质"), "Material");
			return SMaterial::MakeDefault();
		}
		// 2) material 字段: 指向另一个材质资产
		if (!matRef.empty()) {
			auto& mgr = SAssetsManager::GetInstance();
			// ★ "//xxx" -> 项目资源目录; "#xxx" -> 引擎内置 (语义在 SPath 里)
			const SPath mp(matRef);
			const auto handle = mgr.LoadAsset(mp);
			auto m = mgr.GetAssetAs<SMaterial>(handle.uuid);
			if (m) return m;
			// ★ 材质加载失败不阻断整个资产: 退回默认材质继续渲染
			SIX_WARNING(std::string("[Material] 材质资产加载失败, 退回默认材质: ") + matRef, "Material");
		}
		// 3) 引擎默认材质
		return SMaterial::MakeDefault();
	}
}
