#include "FPSShow.h"

bool FPSPrint::Init() {
	return true;
}
void FPSPrint::Update() {
    m_acc += Six::SGetTimer()->deltatime;
    if (m_acc >= 1.0f) { // 每秒汇总一次
        std::cout << "FPS: " << M_TIMER.GetFPS()
                  << "  draw calls: " << Six::SRenderer::Get().GetDrawCallCount()
                  << std::endl;
        m_acc = 0.f;
    }
    if (M_INPUT.IsKeyPressed(Six::SKeyCodes::SKEY_EQUAL))
    {

    }
}
void FPSPrint::End() {}