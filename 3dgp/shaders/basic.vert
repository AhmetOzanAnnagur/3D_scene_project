// VERTEX SHADER

#version 330

// Matrices
uniform mat4 matrixProjection;
uniform mat4 matrixView;
uniform mat4 matrixModelView;

// Materials
uniform vec3 materialAmbient;
uniform vec3 materialDiffuse;

// Vertex attributes
in vec3 aVertex;
in vec3 aNormal;
in vec2 aTexCoord;

// Output to the fragment shader
out vec4 color;			// ambient, emissive and directional light (per-vertex)
out vec4 position;		// vertex position in eye space - for the per-fragment point lights
out vec3 normal;		// vertex normal in eye space - for the per-fragment point lights
out vec2 texCoord0;		// texture coordinate

// Light declarations
struct AMBIENT
{
	vec3 color;
};
uniform AMBIENT lightAmbient;
uniform AMBIENT lightEmissive;	// light given off by the object itself - only used for the bulbs

struct DIRECTIONAL
{
	vec3 direction;
	vec3 diffuse;
};
uniform DIRECTIONAL lightDir;

vec4 AmbientLight(AMBIENT light)
{
	// Calculate Ambient Light
	return vec4(materialAmbient * light.color, 1);
}

vec4 DirectionalLight(DIRECTIONAL light)
{
	// Calculate Directional Light
	vec4 color = vec4(0, 0, 0, 0);
	vec3 L = normalize(mat3(matrixView) * light.direction);
	float NdotL = dot(normal, L);
	color += vec4(materialDiffuse * light.diffuse, 1) * max(NdotL, 0);
	return color;
}

void main(void)
{
	// calculate position
	position = matrixModelView * vec4(aVertex, 1.0);
	gl_Position = matrixProjection * position;

	// calculate normal
	normal = normalize(mat3(matrixModelView) * aNormal);

	// calculate texture coordinate
	texCoord0 = aTexCoord;

	// calculate light
	color = vec4(0, 0, 0, 1);
	color += AmbientLight(lightAmbient);
	color += AmbientLight(lightEmissive);
	color += DirectionalLight(lightDir);
}
