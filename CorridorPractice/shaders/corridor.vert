#version 330 core

layout(location = 0) in vec3 position;
layout(location = 1) in vec3 color;
layout(location = 2) in float objectColorFlag;

uniform mat4 model = mat4(1.0);
uniform mat4 view;
uniform mat4 projection;

out vec3 surfaceColor;
out vec3 worldPosition;
flat out float useObjectColor;

void main()
{
    surfaceColor = color;
    vec4 transformed = model * vec4(position, 1.0);
    worldPosition = transformed.xyz;
    useObjectColor = objectColorFlag;
    gl_Position = projection * view * transformed;
}