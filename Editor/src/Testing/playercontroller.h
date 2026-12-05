#pragma once
#include <SixEngine.h>

class PlayerController : public Six::SProgram {
	SIX_PROGRAM(PlayerController)
public:
	virtual bool Init() override;
	virtual void Update() override;
	virtual void End() override;
public:
	float speed = 1.f;
	float sensitivity = 1.f;
private:
	Six::STransform* m_transform = nullptr;
	float pitch = 0.f, yaw = 0.f;
private:
	void Move();
	void Look();
};

// ★ 反射注册(同 YSpin: 进 Engine.dll 那份全局反射表)
SIX_REGISTER_CLASS_CREATABLE(PlayerController)
inline bool _reg_PlayerController = []() {
	SIX_REGISTER_PROPERTY(PlayerController, speed, Six::SReflectionType::Float)
	SIX_REGISTER_PROPERTY(PlayerController, sensitivity, Six::SReflectionType::Float)
	return true;
}();