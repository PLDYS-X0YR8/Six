#pragma once
#include "sixcore.h"
#include "../../System.h"
#include <glm/glm.hpp>

namespace Six {
	class SIXAPI SEnvironment :public SSystem {
		SIX_SYSTEM(SEnvironment)
	public:
		void SetSkyColor(glm::vec3 s);
		void SetGroundColor(glm::vec3 g);
		void SetIntensity(float i);
		glm::vec3 GetSkyColor();
		glm::vec3 GetGroundColor();
		float GetIntensity();
		glm::vec3* GetSkyColorPtr();
		glm::vec3* GetGroundColorPtr();
		float* GetIntensityPtr();
		// ★ 反射注册 —— 必须在【类内】展开:
		//   m_sky/m_ground/m_intensity 是 private, 只有类内的 lambda 才拿得到。
		static void RegisterReflection() {
			SIX_REGISTER_PROPERTY(SEnvironment, m_sky, SReflectionType::Color)
			SIX_REGISTER_PROPERTY(SEnvironment, m_ground, SReflectionType::Color)
			SIX_REGISTER_PROPERTY(SEnvironment, m_intensity, SReflectionType::Float)
		}
		virtual bool Init() override;
		virtual void Update() override;
		virtual void End() override;
	private:
		glm::vec3 m_sky{ 0.20f,0.22f,0.28f };
		glm::vec3 m_ground{ 0.10f,0.09f,0.08f };
		float m_intensity = 1;
	};
	// ★ System 是场景级唯一的 -> 不生成"新建实例"工厂
	SIX_REGISTER_CLASS(SEnvironment)
	inline bool _reg_SEnvironment = []() {
		SEnvironment::RegisterReflection();
		return true;
	}();
}