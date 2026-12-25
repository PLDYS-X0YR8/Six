#pragma once
#include <SixEngine.h>

namespace SixEditor {
	class SEPanel:public Six::SEventTarget {
	public:
	    explicit SEPanel(int priority = 400) : Six::SEventTarget(priority) {}
		virtual void Render() = 0;
		virtual const char* GetTitle() = 0;
        virtual bool IsImportant() = 0;
        virtual bool IsOpen() { return m_open; }
		virtual void SetOpen(bool open) { m_open = open; }
		virtual void OnEvent(Six::SEvent& e) = 0;
        virtual void OnInit() {}
	protected:
		bool m_open = true;
	};

    class SEPanelRegistry {
    public:
        using PanelFactory = std::function<std::unique_ptr<SEPanel>()>;
        using PanelPtr = std::unique_ptr<SEPanel>;
        static SEPanelRegistry& Get() {
            static SEPanelRegistry inst;   // inline 函数里的 static：整个 exe 只有一份
            return inst;
        }

        void Register(const std::string& name, PanelFactory f) {
            m_factories[name] = std::move(f);
        }

        const std::unordered_map<std::string, PanelFactory>& All() const {
            return m_factories;
        }
        void CreateAll(std::unordered_map<std::string, SEPanel*>& out) {
            for (auto& [name, f] : m_factories) {
                if (f) out[name] = f().release();
            }
        }

    private:
        std::unordered_map<std::string, PanelFactory> m_factories;
    };

    template<typename T>
    struct SPanelRegistrar {
        explicit SPanelRegistrar(const char* name) {
            SEPanelRegistry::Get().Register(name, [] {
                return std::make_unique<T>();
                });
        }
    };
    struct SPanelFactoryRegistrar {
        SPanelFactoryRegistrar(const char* name, SEPanelRegistry::PanelFactory f) {
            SEPanelRegistry::Get().Register(name, std::move(f));
        }
    };
#define REGISTER_PANEL(T, Name) \
    inline SixEditor::SPanelRegistrar<T> _reg_panel_##T{Name}
#define REGISTER_PANEL_FACTORY(Tag, Name, Fn) \
    inline SixEditor::SPanelFactoryRegistrar _reg_panel_factory_##Tag{Name, Fn}
}
