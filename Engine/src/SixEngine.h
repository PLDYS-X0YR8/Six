#pragma once
#include "Core/Scene/Entity.h"
#include "Core/Scene/Component.h"
#include "Core/Scene/System.h"
#include "Core/Scene/Program.h"
#include "Core/Scene/TypeRegistry.h"
#include "Core/Scene/SceneTree.h"
#include "Core/Timer.h"
#include "Core/Log.h"
#include "Core/Event/Event.h"
#include "Core/Event/EventBus.h"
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
#include "Core/Scene/ECS/component/Transform.h"
#include "Core/Scene/ECS/component/RenderRes.h"
#include "Core/Scene/ECS/component/RenderInstanceableTag.h"
#include "Core/Scene/ECS/system/RenderSystem.h"
#include "Core/Scene/ECS/system/PhysicsSystem.h"
#include "Core/Scene/ECS/component/Camera.h"
#include "Core/Scene/ECS/system/ProcessClose.h"
#include "Core/Scene/ECS/system/Environment.h"
#include "Core/Scene/ECS/system/AudioSystem.h"
#include "Core/Scene/ECS/component/RigidBody.h"
#include "Core/Scene/ECS/component/Collider.h"
#include "Core/Scene/ECS/component/AudioSource.h"
#include "Core/Scene/ECS/Eng_Registry.h"
#include "Core/Project/Project.h"
#include "Core/Project/ProjectConfig.h"
#include "Core/Project/ProjectConf.h"
#include "Core/Defines/AllDefines.h"
#include "Core/Audio/Audio.h"
#include "Core/Audio/AudioManager.h"
#include "Core/Utils.h"

#ifndef SIX_NO_WRAPPER
	#define M_INPUT  Six::SInput::Get()
	#define M_RENDER  Six::SRenderer::Get()
	#define M_PHYSICS  Six::SPhysics::Get()
	#define M_EVENTBUS  Six::SEventBus::Get()
	#define M_ASSETSMANAGER  Six::SAssetsManager::GetInstance()
	#define M_APP    (*Six::SGetApp())
	#define M_PROJ    (*Six::SAppContext::Project())
	#define M_ACTIVE    (Six::SGetApp()->GetActiveScene())
	#define M_TIMER  (*Six::SGetTimer())
#endif