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