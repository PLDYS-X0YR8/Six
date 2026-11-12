#pragma once
#include "Core/Render/Shader.h"

namespace Six {
	// OpenGL 后端的着色器实现。
	// 接口(SShader)在 Core/Render/Shader.h,这里是 GL 版本。
	// 命名规则: 接口类 S<Name> / 实现类 S_GL<Name> / 文件名 GL<Name>.h
	class SIXAPI S_GLShader : public SShader {
	public:
		S_GLShader(const std::string& vert, const std::string& frag);
		// ★ 空壳构造: 什么都不做(不建 GL program), 等 Compile()。
		//   资产系统走"建空壳 -> Load() -> Compile()" 这条路时用它。
		S_GLShader();
		virtual ~S_GLShader() override;
		static S_GLShader* Create(const std::string& vert, const std::string& frag);
		// ★ 空壳工厂
		static S_GLShader* Create();

		// ★ 编译: 从 vert/frag 源码文件建 GL program
		virtual bool Compile(const std::string& vert, const std::string& frag) override;

		virtual void Bind() const override;
		virtual void Unbind() const override;
		virtual void SetUniform(const std::string& name, int v) override;
		virtual void SetUniform(const std::string& name, float v) override;
		virtual void SetUniform(const std::string& name, bool v) override;
		virtual void SetUniform(const std::string& name, float v1, float v2) override;
		virtual void SetUniform(const std::string& name, float v1, float v2, float v3) override;
		virtual void SetUniform(const std::string& name, float v1, float v2, float v3, float v4) override;
		virtual void SetUniform(const std::string& name, glm::vec2 v) override;
		virtual void SetUniform(const std::string& name, glm::vec3 v) override;
		virtual void SetUniform(const std::string& name, glm::vec4 v) override;
		virtual void SetUniform(const std::string& name, glm::mat4 m) override;
		virtual void SetUniform(const std::string& name, STexture* texture, int slot = 0) override;
	protected:
		virtual int GetUniformLocation(const std::string& name);
	};
}
