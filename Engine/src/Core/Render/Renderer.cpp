#include "spch.h"
#include "Renderer.h"
#include "Shader.h"
#include "Mesh.h"
#include "Window.h"
#include "Core/Assets/FileSystem.h"
#include <glad/glad.h>
#include <glfw3.h>
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>

namespace Six {
    void SRenderer::SetWindow(SWindow* w)
    {
        // ★ 只借用: 所有权在 SApplication, 这里绝不 delete
        m_window = w;
    }

    bool SRenderer::Init() {
		m_renderApi.reset(SRenderAPI::Create());
        return m_renderApi->Init();
    }

    void SRenderer::Draw(SCamInfo& cinfo,SLightInfo& linfo) {
        if (!m_renderApi) {
            m_renderApi.reset(SRenderAPI::Create());
        }
        if (m_window) {
            const auto& d = m_window->GetData();
            m_renderApi->SetClearColor(d.clearColor.x, d.clearColor.y, d.clearColor.z, d.clearColor.a);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glViewport(0, 0, d.width, d.height);
        }
        m_renderApi->Clear();
        m_drawCalls = 0;
        for (auto& command : m_commands) {
            if (!command.material || !command.mesh) continue;
            command.material->Bind();
            command.material->shader->SetUniform("uProjection", cinfo.projection);
            command.material->shader->SetUniform("uView", cinfo.view);
            command.material->shader->SetUniform("uDLightCount", (int)linfo.dirLights.size());
            command.material->shader->SetUniform("uViewPos", cinfo.pos);
            for (size_t i = 0; i < linfo.dirLights.size(); i++) {
                // ★ 方向光方向 = 实体 Transform 的 forward; 没挂 Transform 的光源要跳过(否则空指针)
                auto* lightOwner = linfo.dirLights[i]->GetOwner();
                auto* lightTr = lightOwner ? lightOwner->GetComponent<STransform>() : nullptr;
                if (!lightTr) continue;
                command.material->shader->SetUniform("uDLights["+std::to_string(i) + "].direction", lightTr->GetForward());
                command.material->shader->SetUniform("uDLights["+std::to_string(i) + "].intensity", linfo.dirLights[i]->intensity);
                command.material->shader->SetUniform("uDLights["+std::to_string(i) + "].color", linfo.dirLights[i]->color);
            }
            // ★ 实例化: 单体就是 count=1 的批次, 引擎统一走 glDrawElementsInstanced
            //   ★ 用 data()+offset 而不是 &m_instanceData[offset]:
            //     vector 连续, data()+offset 才是 n 个 mat4 的连续起点。
            const int n = command.instanceCount > 0 ? command.instanceCount : 1;
            if (command.instanceOffset < 0 ||
                (size_t)command.instanceOffset + n > m_instanceData.size()) continue;
            command.mesh->BindInstances(m_instanceData.data() + command.instanceOffset, n);
            command.mesh->Bind();
            command.mesh->Draw(n);
            ++m_drawCalls;
        }
        // Draw 不清 m_commands — 让后续 DrawTo 清(避免双画丢失)
    }

    void SRenderer::DrawTo(SViewport* vp, SCamInfo& cam, SLightInfo& light)
    {
        if (!m_renderApi) m_renderApi.reset(SRenderAPI::Create());
        glm::vec4 cc = m_window ? m_window->GetData().clearColor : glm::vec4(1.f, 1.f, 1.f, 1.f);
        m_renderApi->SetClearColor(cc.x, cc.y, cc.z, cc.w);

        // projection 用局部副本: DrawTo 不应该改调用方传进来的 cinfo
        glm::mat4 proj = cam.projection;

        if (vp) {
            vp->BindViewport();
            if (vp->GetWidth() > 0 && vp->GetHeight() > 0) {
                float vpAspect = (float)vp->GetWidth() / (float)vp->GetHeight();
                proj = glm::perspective(glm::radians(cam.fov), vpAspect, cam.nearPlane, cam.farPlane);
            }
        } else if (m_window) {
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glViewport(0, 0, m_window->GetData().width, m_window->GetData().height);
        }

        m_renderApi->Clear();
        m_drawCalls = 0;

        for (auto& command : m_commands) {
            if (!command.material || !command.mesh) continue;
            command.material->Bind();
            command.material->shader->SetUniform("uProjection", proj);
            command.material->shader->SetUniform("uView", cam.view);
            command.material->shader->SetUniform("uDLightCount", (int)light.dirLights.size());
            command.material->shader->SetUniform("uViewPos", cam.pos);
            for (size_t i = 0; i < light.dirLights.size(); i++) {
                // ★ 方向光方向 = 实体 Transform 的 forward; 没挂 Transform 的光源要跳过(否则空指针)
                auto* lightOwner = light.dirLights[i]->GetOwner();
                auto* lightTr = lightOwner ? lightOwner->GetComponent<STransform>() : nullptr;
                if (!lightTr) continue;
                command.material->shader->SetUniform("uDLights[" + std::to_string(i) + "].direction", lightTr->GetForward());
                command.material->shader->SetUniform("uDLights[" + std::to_string(i) + "].intensity", light.dirLights[i]->intensity);
                command.material->shader->SetUniform("uDLights[" + std::to_string(i) + "].color", light.dirLights[i]->color);
            }
            // ★ 实例化: 单体就是 count=1 的批次, 引擎统一走 glDrawElementsInstanced
            //   ★ 用 data()+offset 而不是 &m_instanceData[offset]:
            //     vector 连续, data()+offset 才是 n 个 mat4 的连续起点。
            const int n = command.instanceCount > 0 ? command.instanceCount : 1;
            if (command.instanceOffset < 0 ||
                (size_t)command.instanceOffset + n > m_instanceData.size()) continue;
            command.mesh->BindInstances(m_instanceData.data() + command.instanceOffset, n);
            command.mesh->Bind();
            command.mesh->Draw(n);
            ++m_drawCalls;
        }

        if (vp) vp->UnbindViewport();
        m_commands.clear();
        m_instanceData.clear();
    }

    void SRenderer::ClearDefaultFrameBuffer() {
        if (!m_renderApi) {
            m_renderApi.reset(SRenderAPI::Create());
        }
        if (!m_window) return;
        const auto& d = m_window->GetData();
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, d.width, d.height);
        const glm::vec4& c = d.clearColor;
        m_renderApi->SetClearColor(c.x, c.y, c.z, c.w);
        m_renderApi->Clear();
    }

    // ★ 全屏 blit 用的一对最小 shader:
    //   顶点用 gl_VertexID 生成全屏三角形 -> 不需要任何 VBO
    //   片元直接采样纹理 -> 绕开了"FBO 不能跨 context"的问题(纹理是 shareable 的)
    static const char* kBlitVert = R"(#version 330 core
out vec2 vUV;
void main() {
    vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    vUV = p;
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
})";
    static const char* kBlitFrag = R"(#version 330 core
in vec2 vUV;
uniform sampler2D uTex;
out vec4 FragColor;
void main() {
    // ★ 上下翻转: FBO 纹理原点在左下, 屏幕原点在左上
    FragColor = texture(uTex, vec2(vUV.x, 1.0 - vUV.y));
})";

    bool SRenderer::InitBlitShader() {
        if (m_blitProgram) return true;
        auto compile = [](GLenum type, const char* src) -> GLuint {
            GLuint s = glCreateShader(type);
            glShaderSource(s, 1, &src, nullptr);
            glCompileShader(s);
            GLint ok = 0;
            glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
            if (!ok) {
                char log[1024];
                glGetShaderInfoLog(s, sizeof(log), nullptr, log);
                std::cerr << "[Renderer] blit shader 编译失败: " << log << std::endl;
                glDeleteShader(s);
                return 0;
            }
            return s;
        };
        GLuint vs = compile(GL_VERTEX_SHADER, kBlitVert);
        if (!vs) return false;
        GLuint fs = compile(GL_FRAGMENT_SHADER, kBlitFrag);
        if (!fs) { glDeleteShader(vs); return false; }
        GLuint prog = glCreateProgram();
        glAttachShader(prog, vs);
        glAttachShader(prog, fs);
        glLinkProgram(prog);
        glDeleteShader(vs); glDeleteShader(fs);
        GLint ok = 0;
        glGetProgramiv(prog, GL_LINK_STATUS, &ok);
        if (!ok) {
            char log[1024];
            glGetProgramInfoLog(prog, sizeof(log), nullptr, log);
            std::cerr << "[Renderer] blit program 链接失败: " << log << std::endl;
            glDeleteProgram(prog);
            return false;
        }
        m_blitProgram = prog;
        return true;
    }

    unsigned int SRenderer::EnsureBlitVAO() {
        // ★ 按 context 懒建 VAO —— VAO 不是 shareable 的
        void* ctx = (void*)glfwGetCurrentContext();
        auto it = m_blitVAOs.find(ctx);
        if (it != m_blitVAOs.end()) return it->second;
        GLuint vao = 0;
        glGenVertexArrays(1, &vao);
        m_blitVAOs.emplace(ctx, vao);
        return vao;
    }

    void SRenderer::PresentTexture(unsigned int texId, int targetWidth, int targetHeight) {
        if (texId == 0) return;
        if (!m_blitProgram && !InitBlitShader()) return;
        const GLuint vao = EnsureBlitVAO();
        if (!vao) return;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        if (targetWidth > 0 && targetHeight > 0)
            glViewport(0, 0, targetWidth, targetHeight);
        glUseProgram(m_blitProgram);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texId);
        glUniform1i(glGetUniformLocation(m_blitProgram, "uTex"), 0);
        glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glBindVertexArray(0);
        glUseProgram(0);
    }

    void SRenderer::Submit(SMesh* mesh, SMaterial* material, const glm::mat4* matrices, int count)
    {
        SRenderCommand cmd;
        cmd.mesh = mesh;
        cmd.material = material;
        cmd.instanceOffset = (int)m_instanceData.size();
        if (matrices && count > 0)
        {
            m_instanceData.insert(m_instanceData.end(), matrices, matrices + count);
            cmd.instanceCount = count;
        }
        else
        {
            // 兜底: 至少塞一个实例, 免得 instanceCount=0 什么都不画
            m_instanceData.push_back(glm::mat4(1.f));
            cmd.instanceCount = 1;
        }
        m_commands.push_back(cmd);
    }

    void SRenderer::Shutdown() {
    }
    void SRenderer::SetRenderMode(SRenderAPI::SRenderMode mode)
    {
        if (m_renderApi) m_renderApi->SetRenderMode(mode);
    }
}