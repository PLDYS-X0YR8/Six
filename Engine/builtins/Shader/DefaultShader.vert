#version 330 core

layout (location = 0) in vec3 vPos;
layout (location = 1) in vec2 vTexCoord;
layout (location = 2) in vec3 vNormal;
// ★ 实例化矩阵: GLSL 里 mat4 属性占【4 个连续 location】-> 3,4,5,6
//   GLM 的 mat4 内存布局是 column-major, GL 默认也按 column-major 读 -> 不用转置
//   ★ 单体物体也是 count=1 的实例批次, 所以这里没有 uniform 版本的分支:
//     走 uniform 那条路时 attribute 没有有效数据 -> 顶点位置全 0 -> 模型直接消失
// ★ 实例矩阵: 用 4 个独立 vec4, 不用 in mat4
//   原因: mat4 属性从多个 location 填充时的行/列顺序在不同驱动上不一致,
//   实测本机拿到的是【转置】矩阵 -> 顶点被拉到无穷远(满屏拉丝)。
//   4 个 vec4 没有这个歧义: location 3+i 就是 glm mat4 的第 i 列,
//   mat4(c0,c1,c2,c3) 按列重建 -> 跟 glm 的 column-major 内存布局严格对应。
layout (location = 3) in vec4 iT0;
layout (location = 4) in vec4 iT1;
layout (location = 5) in vec4 iT2;
layout (location = 6) in vec4 iT3;

out vec2 texCoord;
out vec3 worldPos;
out vec3 fNormal;

uniform mat4 uView;
uniform mat4 uProjection;

void main(){
    mat4 iTransform = mat4(iT0, iT1, iT2, iT3);
    vec4 wPos = iTransform * vec4(vPos, 1.0);
    worldPos = wPos.xyz;
    gl_Position = uProjection*uView*iTransform * vec4(vPos, 1.0);
    texCoord = vTexCoord;
    // uniform-scale 下 mat3(iTransform) ≈ normal matrix;足够 cube 使用
    fNormal = mat3(iTransform) * vNormal;
    fNormal = length(fNormal) > 0.0 ? normalize(fNormal) : vec3(0.0, 0.0, 1.0);
}