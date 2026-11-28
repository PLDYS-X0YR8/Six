#pragma once
#include <glm/glm.hpp>
#include "PhysicsMaterial.h"
namespace Six {
	enum class SColliderShape {
		Box,
		Sphere,
		Capsule
	};
	struct SIXAPI SColliderDesc {
		SColliderShape shape = SColliderShape::Box;
		glm::vec3 origin = glm::vec3(0.0f);
		glm::vec3 halfExtents = glm::vec3(0.5f); 
		float radius = 0.5f;                     
		float height = 1.0f;
		bool isTrigger = false;
		std::unique_ptr<SPhysicsMaterial> mat;

	};
}