#pragma once
#include <SixEngine.h>

class YSpin : public Six::SProgram {
	SIX_PROGRAM(YSpin)
public:
	virtual bool Init() override;
	virtual void Update() override;
	virtual void End() override;
public:
	float speed = 0.2f;
};

// ★ 反射注册 —— Editor 侧的类也进【同一张】反射表
//   (SGetRR 是 SIXAPI, 整个进程只有 Engine.dll 里那一份)
SIX_REGISTER_CLASS_CREATABLE(YSpin)
inline bool _reg_YSpin = []() {
	SIX_REGISTER_PROPERTY(YSpin, speed, Six::SReflectionType::Float)
	return true;
}();