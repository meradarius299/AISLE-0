#version 410 core
#include "wind.glsl"
uniform int vegetation;

layout(location=0) in vec3 vPosition;
layout(location=1) in vec3 vNormal;
layout(location=2) in vec2 vTexCoords;

out vec3 fPosition;
out vec3 fWorld;
out vec3 fNormal;
out vec2 fTexCoords;

uniform mat4 model;
uniform mat4 instances[32];
uniform bool instanced;
uniform mat4 view;
uniform mat4 projection;

void main() 
{
	mat4 transform=instanced?instances[gl_InstanceID]:model;
	vec4 world=transform*vec4(vPosition,1.);
    if(vegetation>0) world.xyz+=sway(world.xyz,vPosition.y,vegetation);
	gl_Position=projection*view*world;
	fWorld=world.xyz;
	fPosition = vPosition;
	// Instance batches have only rotation, translation and uniform scale.
	fNormal=instanced?mat3(transform)*vNormal:vNormal;
	fTexCoords = vTexCoords;
}
