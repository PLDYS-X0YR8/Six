#pragma once
#include <SixEngine.h>

class FPSPrint : public Six::SSystem {
	SIX_SYSTEM(FPSPrint)
public:
	virtual bool Init() override;
	virtual void Update() override;
	virtual void End() override;
private:
	float m_acc = 0.f;
};

// ★ 反射注册(同 YSpin: 进 Engine.dll 那份全局反射表)
//   FPSPrint 没有可编辑字段, 只登记类型
SIX_REGISTER_CLASS_CREATABLE(FPSPrint)
inline bool _reg_FPSPrint = []() {
	return true;
}();