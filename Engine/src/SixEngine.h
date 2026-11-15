#pragma once
#include "Core/Scene/Entity.h"
#include "Core/Scene/Component.h"
#include "Core/Scene/System.h"
#include "Core/Scene/Program.h"
#include "Core/Timer.h"
#include "Core/Log.h"
#include "Core/Event/Event.h"
#include "Core/Event/EventQueue.h"
#include "Core/Event/Input.h"
#include "Core/Application.h"
#include "Core/AppContext.h"
#include "Core/EntryPoint.h"
#include "Core/Render/Renderer.h"
#include "Core/Render/Window.h"
#include "Core/Render/Mesh.h"
#include "Core/Render/RenderAPI.h"
#include "Core/Render/Shader.h"
#include "Core/Render/GraphicsContext.h"
#include "Core/Render/graphicObj/Material.h"
#include "Core/Render/graphicObj/Texture.h"
#include "Core/Render/graphicObj/Viewport.h"
#include "Core/Physics/Physics.h"
#include "Core/Assets/FileSystem.h"
#include "Core/Assets/AssetsManager.h"
#include "Core/Assets/Model.h"
#include "Core/Scene/Instantiate.h"
#include "Core/Scene/ECS/Transform.h"
#include "Core/Scene/ECS/RenderRes.h"
#include "Core/Scene/ECS/RenderSystem.h"
#include "Core/Scene/ECS/PhysicsSystem.h"
#include "Core/Scene/ECS/Camera.h"
#include "Core/Scene/ECS/ProcessClose.h"
#include "Core/Scene/ECS/Environment.h"
#include "Core/Scene/ECS/RigidBody.h"
#include "Core/Project/Project.h"
#include "Core/Project/ProjectConfig.h"
#include "Core/Defines/AllDefines.h"

#ifndef SIX_NO_WRAPPER
	#define M_INPUT  Six::SInput::Get()
	#define M_RENDER  Six::SRenderer::Get()
	#define M_PHYSICS  Six::SPhysics::Get()
	#define M_EVQ  (*Six::SEventQueue::Get())
	#define M_APP    (*Six::SGetApp())
	#define M_PROJ    (*Six::SAppContext::Project())
	#define M_ACTIVE    (Six::SGetApp()->GetActiveScene())
	#define M_TIMER  (*Six::SGetTimer())
#endif