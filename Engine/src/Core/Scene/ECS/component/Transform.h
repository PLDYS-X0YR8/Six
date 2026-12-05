#pragma once
#include "spch.h"
#include "../../Component.h"
#include "../../Entity.h"
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/mat4x4.hpp>

namespace Six {
	class STransform:public SComponent {
	SIX_COMPONENT(STransform)
	public:
		glm::vec3 position;
		glm::quat rotation;
		glm::vec3 scale;
		// ★ rotation 的默认值必须是【单位四元数】, 不能写 glm::quat():
		//   GLM 0.9.9+ 的 qua() 是 =default, 而 glm::quat() 走的是【值初始化】,
		//   结果 x/y/z/w 四个分量全 0 -> 零长度四元数。
		//   零长度四元数是个雷:
		//     1) 传给 Bullet 的 btQuaternion::normalize() 会踩
		//        btQuaternion.h 的 btAssert(s != 0) -> __debugbreak -> 退出码 0x80000003
		//     2) glm::normalize(它) 会算出 NaN
		//   渲染上一直没露馅, 因为 glm::mat4_cast(零四元数) 恰好等于单位矩阵。
		STransform() : position(0.0f), rotation(glm::quat(1.f, 0.f, 0.f, 0.f)), scale(1.0f) {}
		void Translate(const glm::vec3& delta) {
			position += delta;
		}

		// 局部空间平移：沿物体自己的轴移动
		void TranslateLocal(const glm::vec3& delta) {
			position += rotation * delta;
		}
		void Rotate(const glm::vec3& axis, float angleRad) {
			glm::quat delta = glm::angleAxis(angleRad, glm::normalize(axis));
			rotation = glm::normalize(delta * rotation);
		}

		// 绕物体自己的轴旋转（局部空间）
		void RotateLocal(const glm::vec3& axis, float angleRad) {
			glm::quat delta = glm::angleAxis(angleRad, glm::normalize(axis));
			rotation = glm::normalize(rotation * delta);
		}

		// 用欧拉角追加旋转（编辑器友好）
		void RotateEuler(const glm::vec3& eulerDeg) {
			glm::quat delta = glm::quat(glm::radians(eulerDeg));
			rotation = glm::normalize(delta * rotation);
		}
		// 均匀缩放
		void ScaleBy(float factor) {
			scale *= factor;
		}

		// 非均匀缩放
		void ScaleBy(const glm::vec3& factor) {
			scale *= factor;
		}
		glm::vec3 GetRight() {
			return glm::normalize(glm::vec3(glm::mat4_cast(rotation)[0]));
		}
		glm::vec3 GetUp() {
			return glm::normalize(glm::vec3(glm::mat4_cast(rotation)[1]));
		}
		glm::vec3 GetForward() {
			// ★ OpenGL 约定: 相机看向局部 -Z(而不是 +Z)。
			//   原来返回 +Z 时, lookAt 算出的 right = cross(f, up) = (-1,0,0),
			//   屏幕右变成了世界 -X -> 水平轴整体镜像:
			//   相机往 -X 走时, 画面里的方块也往左跑(应该是往右)。
			//   GetRight()/GetUp() 本来就是 -Z 约定下的正确值, 只有这里多了个符号。
			return glm::normalize(-glm::vec3(glm::mat4_cast(rotation)[2]));
		}
		glm::mat4 GetMatrix() const {
			glm::mat4 translationMatrix = glm::translate(glm::mat4(1.0f), position);
			// 用 mat4_cast 而不是 glm::rotate(angle, axis) ——
			// glm::axis(identity_quat) = (0,0,0), normalize = NaN,会污染整个 matrix
			glm::mat4 rotationMatrix = glm::mat4_cast(rotation);
			glm::mat4 scaleMatrix = glm::scale(glm::mat4(1.0f), scale);
			return translationMatrix * rotationMatrix * scaleMatrix;
		}
		glm::mat4 GetWorldMatrix() const {
			glm::mat4 localMatrix = GetMatrix();
			if (GetOwner()->GetParent()) {
				STransform* parentTransform = GetOwner()->GetParent()->GetComponent<STransform>();
				if (parentTransform) {
					return parentTransform->GetWorldMatrix() * localMatrix;
				}
			}
			return localMatrix;
		}
	};

	SIX_REGISTER_CLASS_CREATABLE(STransform)
	inline bool _reg_STransform = []() {
		SIX_REGISTER_PROPERTY(STransform, position, SReflectionType::Vec3)
		SIX_REGISTER_PROPERTY(STransform, rotation, SReflectionType::Quat)
		SIX_REGISTER_PROPERTY(STransform, scale, SReflectionType::Vec3)
		return true;
	}();
}
