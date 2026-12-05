#pragma once
#include "FPSShow.h"
#include "playercontroller.h"
#include "YSpin.h"
#include <SixEngine.h>

namespace SixEditor {
	enum class EProbeMode { Off, Low, High };

	class SReflProbe : public Six::SSystem {
		SIX_SYSTEM(SReflProbe)
	public:
		EProbeMode m_mode = EProbeMode::Low;
		std::vector<float> m_weights{ 0.25f, 0.5f, 0.75f };
		std::map<std::string, float> m_bias{ {"gain", 1.f}, {"bias", 0.f} };
		int m_calls = 0;
		glm::vec2 v2{};
		glm::vec3 v3{};
		glm::vec4 v4{};
		glm::mat4 m4{};
		

		void Apply(float scale) {
			m_calls++;
			for (auto& w : m_weights) w *= scale;
		}

		bool Init() override { return true; }
		void Update() override {}
		void End() override {}

		static void RegisterReflection() {
			SIX_REGISTER_ENUM_PROPERTY(SReflProbe, m_mode, EProbeMode, "Off|Low|High");
			SIX_REGISTER_VECTOR_PROPERTY(SReflProbe, m_weights, float, Six::SReflectionType::Float);
			SIX_REGISTER_DICT_PROPERTY(SReflProbe, m_bias, float, Six::SReflectionType::Float);
			SIX_REGISTER_PROPERTY(SReflProbe, m_calls, Six::SReflectionType::Int32);
			SIX_REGISTER_FUNC_PROPERTY1(SReflProbe, Apply, float);
			SIX_REGISTER_PROPERTY(SReflProbe, v2, Six::SReflectionType::Vec2);
			SIX_REGISTER_PROPERTY(SReflProbe, v3, Six::SReflectionType::Vec3);
			SIX_REGISTER_PROPERTY(SReflProbe, v4, Six::SReflectionType::Vec4);
			SIX_REGISTER_PROPERTY(SReflProbe, m4, Six::SReflectionType::Mat4);
		}
	};

	void Registry();
}
