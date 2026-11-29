#version 330 core

out vec2 panelUV;

void main()
{
    panelUV = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    gl_Position = vec4(panelUV * 2.0 - 1.0, 0.0, 1.0);
}
