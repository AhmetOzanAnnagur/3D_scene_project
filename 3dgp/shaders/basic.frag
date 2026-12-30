// FRAGMENT SHADER

#version 330

// Materials
uniform vec3 materialDiffuse;
uniform vec3 materialSpecular;
uniform float shininess;

// View Matrix
uniform mat4 matrixView;

// Texture
uniform sampler2D texture0;

// Input from the vertex shader
in vec4 color;
in vec4 position;
in vec3 normal;
in vec2 texCoord0;

// Output to the screen
out vec4 outColor;

// Point lights - one in each desk lamp - calculated per fragment
struct POINT
{
	vec3 position;
	vec3 diffuse;
	vec3 specular;
};
uniform POINT lightPoint1;
uniform POINT lightPoint2;

vec4 PointLight(POINT light)
{
	// Calculate Point Light
	vec4 color = vec4(0, 0, 0, 0);
	vec3 N = normalize(normal);		// the interpolated normal needs normalising again
	vec3 L = normalize((matrixView * vec4(light.position, 1)).xyz - position.xyz);
	float NdotL = dot(N, L);
	color += vec4(materialDiffuse * light.diffuse, 1) * max(NdotL, 0);

	// Calculate Specular Light (only on the side facing the light)
	vec3 V = normalize(-position.xyz);
	vec3 R = reflect(-L, N);
	float RdotV = dot(R, V);
	if (NdotL > 0)
		color += vec4(materialSpecular * light.specular * pow(max(RdotV, 0), shininess), 1);
	return color;
}

void main(void)
{
	outColor = color;
	outColor += PointLight(lightPoint1);
	outColor += PointLight(lightPoint2);
	outColor *= texture(texture0, texCoord0);
}
