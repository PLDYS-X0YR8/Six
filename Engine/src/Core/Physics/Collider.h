#pragma once
#include <glm/glm.hpp>
#include "PhysicsMaterial.h"
namespace Six {
	enum class SColliderShape {
		Box,
		Sphere,
		Capsule
	};
	// ★ 碰撞体参数快照 —— SColliderDesc 里带 unique_ptr 材质, 没法整体比较,
	//   所以单独存一份只含物理相关字段的, 用来判断"形状要不要换"。
	//   语义跟 SColliderDesc 一致: halfExtents 是【半长】。
	struct SIXAPI SColliderParams {
		SColliderShape shape = SColliderShape::Box;
		glm::vec3 origin = glm::vec3(0.0f);
		glm::vec3 extents = glm::vec3(0.5f);
		float radius = 0.5f;
		float height = 1.0f;
		bool operator==(const SColliderParams& o) const {
			return shape == o.shape && origin == o.origin
				&& extents == o.extents
				&& radius == o.radius && height == o.height;
		}
		bool operator!=(const SColliderParams& o) const { return !(*this == o); }
	};
	struct SIXAPI SColliderDesc {
		SColliderShape shape = SColliderShape::Box;
		glm::vec3 origin = glm::vec3(0.0f);
		glm::vec3 extents = glm::vec3(0.5f); 
		float radius = 0.5f;                     
		float height = 1.0f;
		bool isTrigger = false;
		std::unique_ptr<SPhysicsMaterial> mat;

	};
}