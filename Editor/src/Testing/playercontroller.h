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
private:
	Six::STransform* m_transform = nullptr;
	float pitch = 0.f, yaw = 0.f;
	float sensitivity = 1.f;
private:
	void Move();
	void Look();
};