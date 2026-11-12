#pragma once
#include "spch.h"
#include "graphicObj/Texture.h"
#include "../Assets/AssetsManager.h"
#include <glm/glm.hpp>
namespace Six{
	// ★ SShader 现在同时是渲染接口和"着色器资产":
	//   资产文件形如 {"asset-type":"Shader","items":{"vertexShader":"#Shader/x.vert","fragmentShader":"#Shader/x.frag"}}
	//   Manager 建空壳 -> 调 Load(path) -> 读 json -> Compile(vert, frag)
	class SIXAPI SShader : public SAsset
	{
	public:
		SShader() = default;
		// ★ 必须是虚析构: SMaterial 持有 SShader*, delete 时要能正确调到 GL 实现的析构
		virtual ~SShader() = 0;
		// 工厂: 按当前渲染后端创建对应实现(参照 STexture::Create 的写法)
		static SShader* Create(const std::string& vert, const std::string& frag);
		// ★ 空壳工厂: 只造对象不编译, 等 Load(path) 拿到 vert/frag 路径再 Compile。
		//   注意: 和上面那个 Create 同名重载 -> 取函数指针时必须显式 static_cast。
		static SShader* Create();
		// ★ 资产自己读盘: 从资产 json 拿 vertexShader / fragmentShader 路径, 再 Compile。
		//   成功返回 this, 失败返回 nullptr。
		SAsset* Load(SPath& path) override;
		// ★ 编译(纯虚, 各渲染后端自己实现)
		virtual bool Compile(const std::string& vert, const std::string& frag) = 0;
		virtual void Bind() const = 0;
		virtual void Unbind() const = 0;
		virtual unsigned int GetId() const { return m_id; }
		virtual bool IsValid() const { return m_id != 0; }
		virtual void SetUniform(const std::string& name, int v) = 0;
		virtual void SetUniform(const std::string& name, float v) = 0;
		virtual void SetUniform(const std::string& name, bool v) = 0;
		virtual void SetUniform(const std::string& name, float v1,float v2) = 0;
		virtual void SetUniform(const std::string& name, float v1, float v2, float v3) = 0;
		virtual void SetUniform(const std::string& name, float v1, float v2, float v3,float v4) = 0;
		virtual void SetUniform(const std::string& name, glm::vec2 v) = 0;
		virtual void SetUniform(const std::string& name, glm::vec3 v) = 0;
		virtual void SetUniform(const std::string& name, glm::vec4 v) = 0;
		virtual void SetUniform(const std::string& name, glm::mat4 m) = 0;
		virtual void SetUniform(const std::string& name, STexture* texture, int slot = 0) = 0;
	protected:
		unsigned int m_id = 0;
		std::unordered_map<std::string, int32_t> m_locationCache;
	};
}
