#include "YSpin.h"

bool YSpin::Init() {
	return true;
}

void YSpin::Update() {
	// ★ 不再直接改 Transform。
	//   这里只表达"以 speed 角速度绕 Y 轴自旋"的【意图】,
	//   由物理系统每帧写进物理世界, 物理积分完之后再以增量回到 Transform 上。
	//   —— 程序不再抢物理的方向盘, 旋转完全由物理驱动。
	//   (以前是 t->Rotate(...), 结果每帧都被物理的位姿写回擦掉, 自转根本不生效)
	auto rb = m_owner->GetComponent<Six::SRigidBody>();
	if (!rb) return;
	rb->angularVelocity = glm::vec3(0.f, speed, 0.f);
}

void YSpin::End() {

}