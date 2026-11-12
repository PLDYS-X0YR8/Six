#pragma once
#include "sixcore.h"
#include "Texture.h"
#include "../Shader.h"

namespace Six {
	// ★ SMaterial 现在也是资产:
	//   {"asset-type":"Material","items":{"shader":"//shader1.sixasset.json","albedo":"#Texture/x.png",...}}
	//   json 字段和下面的成员几乎一一对应, 所以直接让本体当资产载体, 不套壳。
	class SIXAPI SMaterial : public SAsset
	{
	public:
		// ★ 空壳工厂: 只 new 出来, 数据由 Load(path) 填
		static std::shared_ptr<SMaterial> Create();
		// ★ 资产自己读盘: 读 json -> 贴图 + shader 引用
		//   成功返回 this, 失败返回 nullptr
		SAsset* Load(SPath& path) override;
        // ★ 资源用 shared_ptr: 材质一旦进资产系统被多个 entity 共用,
        //   裸指针 + delete 会在第二个使用者析构时把第一个的贴图删掉 -> 下一帧崩。
        std::shared_ptr<SShader> shader;
        std::shared_ptr<STexture> albedo, normal, metallic, roughness, AO, height, detailMask;
        float metallicFactor = 1.0f;
        float roughnessFactor = 1.0f;
        float normalScale = 1.0f;
        float aoStrength = 1.0f;
        glm::vec2 uvScale = { 1,1 }, uvOffset = { 0,0 };
        void Bind();
        void Unbind();
        ~SMaterial();
        static std::shared_ptr<SMaterial> MakeDefault(const std::shared_ptr<SShader>& shader);
		// ★ 无参重载: 引擎默认 shader(#Shader/DefaultShader.*) + 7 张默认贴图
		static std::shared_ptr<SMaterial> MakeDefault();
	};

	// ★ 模型材质参数(从模型文件的 aiMaterial 抽出来的)
	//   has* 标志区分"文件里没写"和"写了但值是 0" —— 0 是合法值, 不能拿 0 当缺省。
	struct SIXAPI SMaterialParams {
		glm::vec4 baseColor = glm::vec4(1.f);
		float metallic = 0.f;      // ★ 缺省按 PBR 惯例: 非金属
		float roughness = 0.5f;    // ★ 缺省按 PBR 惯例: 半糙
		bool hasBaseColor = false;
		bool hasMetallic = false;
		bool hasRoughness = false;
	};

	// ★ 从模型材质参数生成纯色材质(generateMaterial 用)
	//   shader 用引擎默认的 #Shader/DefaultShader.*
	// ★★ 贴图承载: DefaultShader.frag 里 albedo/metallic/roughness/AO/normal/mask
	//   全部是 texture(...), SMaterial 的同名标量成员 shader 根本不读。
	//   所以必须生成 6 张 1x1 贴图, 光填标量成员不生效。
	SIXAPI std::shared_ptr<SMaterial> GenerateMaterialFromModel(const SMaterialParams& params);

	// ★ 三级材质优先级(Mesh / Model 共用):
	//   genMat=true -> GenerateMaterialFromModel(params)
	//   matRef 非空  -> 加载指定的材质资产
	//   都没有       -> SMaterial::MakeDefault()
	SIXAPI std::shared_ptr<SMaterial> ResolveMaterial(bool genMat, const std::string& matRef,
		const SMaterialParams& params);
}