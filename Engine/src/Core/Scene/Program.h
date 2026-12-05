#pragma once
#include "spch.h"
// ★ Program 的派生类要用 SIX_REGISTER_CLASS 注册, 必须能看到反射宏/类型
#include "../Reflection.h"
// ★ 继承 SEventTarget, 需要事件总线接口的完整定义
#include "../Event/EventBus.h"
namespace Six{
	class SEntity;
	class SIXAPI SProgram : public SEventTarget {
	public:
		virtual size_t GetTypeId() const = 0;
		template <typename T>
		static size_t StaticTypeId() {
			static size_t id = m_nextid++;
			return id;
		}
		template <typename T>
		bool is() const { return GetTypeId() == T::GetStaticTypeId(); }
		SProgram();
		virtual ~SProgram();
		SProgram(const SProgram&) = delete;
		SProgram& operator=(const SProgram&) = delete;
		SProgram(SProgram&&) = default;
		SProgram& operator=(SProgram&&) = default;
		virtual bool Init() = 0;
		virtual void Update() = 0;
		virtual void End() = 0;
		virtual void OnDestroy() {}
		virtual void OnAdd() {}
		// ★ 事件入口(SEventTarget 接口): 默认什么都不做。
		//   派生类按需重写, 用 SEventDispatcher 做类型安全的分发。
		void OnEvent(SEvent& e) override {}
		virtual bool IsEnable() const;
		virtual void SetEnable(bool enable);
		virtual std::string GetName() = 0;
		virtual SEntity* GetOwner() const { return m_owner; }
		virtual SEntity* GetOwner() { return m_owner; }
	protected:
		SEntity* m_owner = nullptr;
		bool m_enable = true;
		friend class SEntity;
	private:
		static size_t m_nextid;
	};
}

#define SIX_PROGRAM(cc) \
	public: \
		static size_t GetStaticTypeId() { \
			return StaticTypeId<cc>(); \
		} \
		virtual size_t GetTypeId() const override { return GetStaticTypeId(); }\
		virtual std::string GetName() override { return #cc; }