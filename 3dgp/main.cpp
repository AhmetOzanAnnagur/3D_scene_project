#include <iostream>
#include <GL/glew.h>
#include <3dgl/3dgl.h>
#include <GL/glut.h>
#include <GL/freeglut_ext.h>

// Include GLM core features
#include "glm/glm.hpp"
#include "glm/gtc/matrix_transform.hpp"

#pragma comment (lib, "glew32.lib")

using namespace std;
using namespace _3dgl;
using namespace glm;

// GLSL Program
C3dglProgram program;

// 3D models
C3dglModel table;
C3dglModel vase;
C3dglModel chicken;		// the object riding on the pyramid
C3dglModel lamp;

// Textures
GLuint idTexNone;		// plain white - for the objects without a texture
GLuint idTexWood;		// oak - table and chair frames
GLuint idTexFabric;		// fabric - chair cushions

// Desk lamps - switched on and off with the keys 1 and 2
bool lamp1On = true;
bool lamp2On = true;
float lampPower = 1.0f;	// brightness of both lamps - changed with the + and - keys (0 = dark, 2 = double)

// Pyramid - created directly from vertex arrays (Recipe 0, step 5; data from the lecture)
// base: 8 x 8 square at y = 0, tip at (0, 7, 0)
float vertices[] = {
	-4, 0, -4, 4, 0, -4, 0, 7, 0, -4, 0, 4, 4, 0, 4, 0, 7, 0,
	-4, 0, -4, -4, 0, 4, 0, 7, 0, 4, 0, -4, 4, 0, 4, 0, 7, 0,
	-4, 0, -4, -4, 0, 4, 4, 0, -4, 4, 0, 4 };
float normals[] = {
	0, 4, -7, 0, 4, -7, 0, 4, -7, 0, 4, 7, 0, 4, 7, 0, 4, 7,
	-7, 4, 0, -7, 4, 0, -7, 4, 0, 7, 4, 0, 7, 4, 0, 7, 4, 0,
	0, -1, 0, 0, -1, 0, 0, -1, 0, 0, -1, 0 };
unsigned indices[] = {
	0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 13, 14, 15 };

// buffers names
unsigned vertexBuffer = 0;
unsigned normalBuffer = 0;
unsigned indexBuffer = 0;

// The View Matrix
mat4 matrixView;

// Camera & navigation
float maxspeed = 4.f;	// camera max speed
float accel = 4.f;		// camera acceleration
vec3 _acc(0), _vel(0);	// camera acceleration and velocity vectors
float _fov = 60.f;		// field of view (zoom)

bool init()
{
	// rendering states
	glEnable(GL_DEPTH_TEST);	// depth test is necessary for most 3D scenes
	glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);	// this is the default one; try GL_LINE!
	// glEnable(GL_NORMALIZE), glShadeModel and the fixed lighting were removed (deprecated):
	// the vertex shader now normalises the normals and calculates the light itself

	// Initialise Shaders
	C3dglShader vertexShader;
	C3dglShader fragmentShader;

	if (!vertexShader.create(GL_VERTEX_SHADER)) return false;
	if (!vertexShader.loadFromFile("shaders/basic.vert")) return false;
	if (!vertexShader.compile()) return false;

	if (!fragmentShader.create(GL_FRAGMENT_SHADER)) return false;
	if (!fragmentShader.loadFromFile("shaders/basic.frag")) return false;
	if (!fragmentShader.compile()) return false;

	if (!program.create()) return false;
	if (!program.attach(vertexShader)) return false;
	if (!program.attach(fragmentShader)) return false;
	if (!program.link()) return false;
	if (!program.use(true)) return false;

	// glut additional setup - tells the GLUT teapot which shader inputs take its vertices, normals and texture coordinates
	glutSetVertexAttribCoord3(program.getAttribLocation("aVertex"));
	glutSetVertexAttribNormal(program.getAttribLocation("aNormal"));
	glutSetVertexAttribTexCoord2(program.getAttribLocation("aTexCoord"));

	// load your 3D models here! (after the shaders, so the models connect to the shader inputs)
	if (!table.load("models\\table.obj")) return false;
	if (!vase.load("models\\vase.obj")) return false;
	if (!chicken.load("models\\chicken.obj")) return false;
	if (!lamp.load("models\\lamp.obj")) return false;

	// Textures
	C3dglBitmap bm;
	glActiveTexture(GL_TEXTURE0);

	// oak texture - mipmaps keep it smooth where the model repeats it many times (chair frames, table edges)
	bm.load("models/oak.bmp", GL_RGBA);
	if (!bm.getBits()) return false;
	glGenTextures(1, &idTexWood);
	glBindTexture(GL_TEXTURE_2D, idTexWood);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, bm.getWidth(), bm.getHeight(), 0, GL_RGBA, GL_UNSIGNED_BYTE, bm.getBits());
	glGenerateMipmap(GL_TEXTURE_2D);

	// fabric texture
	bm.load("models/fabric1.png", GL_RGBA);
	if (!bm.getBits()) return false;
	glGenTextures(1, &idTexFabric);
	glBindTexture(GL_TEXTURE_2D, idTexFabric);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, bm.getWidth(), bm.getHeight(), 0, GL_RGBA, GL_UNSIGNED_BYTE, bm.getBits());
	glGenerateMipmap(GL_TEXTURE_2D);

	// none (simple-white) texture
	glGenTextures(1, &idTexNone);
	glBindTexture(GL_TEXTURE_2D, idTexNone);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	BYTE bytes[] = { 255, 255, 255 };
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 1, 1, 0, GL_BGR, GL_UNSIGNED_BYTE, &bytes);

	// Send the texture info to the shaders
	program.sendUniform("texture0", 0);

	// Lights - the point lights are set up in renderScene, where the lamps are placed
	program.sendUniform("lightAmbient.color", vec3(0.1f, 0.1f, 0.1f));			// low ambient light
	program.sendUniform("lightEmissive.color", vec3(0.0f, 0.0f, 0.0f));			// only the bulbs glow
	program.sendUniform("lightDir.direction", vec3(1.0f, 0.5f, 1.0f));			// in world coordinates
	program.sendUniform("lightDir.diffuse", vec3(0.3f, 0.3f, 0.3f));			// dim, so the lamps stand out

	// prepare vertex data
	glGenBuffers(1, &vertexBuffer);
	glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer);
	glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

	// prepare normal data
	glGenBuffers(1, &normalBuffer);
	glBindBuffer(GL_ARRAY_BUFFER, normalBuffer);
	glBufferData(GL_ARRAY_BUFFER, sizeof(normals), normals, GL_STATIC_DRAW);

	// prepare indices array
	glGenBuffers(1, &indexBuffer);
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBuffer);
	glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);

	// Initialise the View Matrix (initial position of the camera)
	// looks down at the scene from a corner of the table
	matrixView = rotate(mat4(1), radians(24.f), vec3(1, 0, 0));
	matrixView *= lookAt(
		vec3(-6.0, 7.5, 7.5),
		vec3(0.0, 7.5, 0.0),
		vec3(0.0, 1.0, 0.0));

	// setup the screen background colour
	glClearColor(0.18f, 0.25f, 0.22f, 1.0f);   // deep grey background

	cout << endl;
	cout << "Use:" << endl;
	cout << "  WASD or arrow key to navigate" << endl;
	cout << "  QE or PgUp/Dn to move the camera up and down" << endl;
	cout << "  Shift to speed up your movement" << endl;
	cout << "  Drag the mouse to look around" << endl;
	cout << "  1 and 2 to switch the desk lamps on and off" << endl;
	cout << "  + and - to make the lamps brighter or dimmer" << endl;
	cout << endl;

	return true;
}

// sets the material of the next object: the ambient colour is the same as the diffuse colour
void setMaterial(vec3 color, vec3 specular = vec3(0.0f), float shine = 10.0f)
{
	program.sendUniform("materialAmbient", color);
	program.sendUniform("materialDiffuse", color);
	program.sendUniform("materialSpecular", specular);
	program.sendUniform("shininess", shine);
}

// lamp.obj parts: 0 = base and arm, 1 = shade, 2 = shade top, 3 = lens under the bulb, 4 = bulb, 5 = switch
void renderLamp(mat4 m, bool on)
{
	glBindTexture(GL_TEXTURE_2D, idTexNone);

	// metal parts - dark and shiny
	setMaterial(vec3(0.15f, 0.15f, 0.17f), vec3(0.9f, 0.9f, 0.9f), 40.0f);
	for (unsigned i : { 0, 1, 2, 5 })
		lamp.render(i, m);

	// bulb and its lens - glow (emissive light) when the lamp is on, plain grey when it is off
	setMaterial(vec3(1.0f, 1.0f, 1.0f));
	program.sendUniform("lightEmissive.color", on ? vec3(1.0f, 1.0f, 1.0f) : vec3(0.0f));	// white glow
	lamp.render(3, m);
	lamp.render(4, m);
	program.sendUniform("lightEmissive.color", vec3(0.0f));	// nothing else glows
}

void renderScene(mat4& matrixView, float time, float deltaTime)
{
	mat4 m;

	// the View Matrix is needed by the shaders to place the lights
	program.sendUniform("matrixView", matrixView);

	// desk lamps - placed first, because their bulbs give the positions of the point lights
	// these matrices place the lamps in the world (no camera yet); read the transforms from the bottom up
	mat4 lamp1 = translate(mat4(1), vec3(-2.4f, 3.8f, -1.4f));		// left back corner of the table
	lamp1 = rotate(lamp1, radians(150.f), vec3(0.0f, 1.0f, 0.0f));	// head turned towards the middle of the table
	lamp1 = scale(lamp1, vec3(0.022f, 0.022f, 0.022f));
	mat4 lamp2 = translate(mat4(1), vec3(2.4f, 3.8f, -1.4f));		// right back corner of the table
	lamp2 = rotate(lamp2, radians(30.f), vec3(0.0f, 1.0f, 0.0f));
	lamp2 = scale(lamp2, vec3(0.022f, 0.022f, 0.022f));

	// point lights - in the middle of each bulb (part 4 of lamp.obj, measured in the model's own units)
	vec4 bulb(-32.76f, 68.06f, -0.08f, 1.0f);
	vec3 warm = vec3(1.0f, 0.8f, 0.4f) * lampPower;		// warm yellow light, made brighter or dimmer with + and -
	program.sendUniform("lightPoint1.position", vec3(lamp1 * bulb));
	program.sendUniform("lightPoint1.diffuse", lamp1On ? warm * 0.5f : vec3(0.0f));
	program.sendUniform("lightPoint1.specular", lamp1On ? warm : vec3(0.0f));
	program.sendUniform("lightPoint2.position", vec3(lamp2 * bulb));
	program.sendUniform("lightPoint2.diffuse", lamp2On ? warm * 0.5f : vec3(0.0f));
	program.sendUniform("lightPoint2.specular", lamp2On ? warm : vec3(0.0f));

	renderLamp(matrixView * lamp1, lamp1On);
	renderLamp(matrixView * lamp2, lamp2On);

	// table - oak texture, a little shiny
	glBindTexture(GL_TEXTURE_2D, idTexWood);
	setMaterial(vec3(1.0f, 1.0f, 1.0f), vec3(0.3f, 0.3f, 0.3f), 20.0f);
	// parts of table.obj: 0 = chair frame, 1 = chair cushions, 2 = table
	m = matrixView;
	m = scale(m, vec3(0.005f, 0.005f, 0.005f));
	table.render(2, m);

	// four chairs - the same model drawn four times, turned around the table
	// the model already stands at the table and faces it, so the front chair needs no move
	// the table is longer than it is deep, so the two end chairs are also moved 1 unit outwards
	mat4 chairs[4];
	chairs[0] = scale(matrixView, vec3(0.005f, 0.005f, 0.005f));													// front
	chairs[1] = scale(rotate(matrixView, radians(180.f), vec3(0.0f, 1.0f, 0.0f)), vec3(0.005f, 0.005f, 0.005f));	// back
	chairs[2] = translate(matrixView, vec3(1.0f, 0.0f, 0.0f));														// right end
	chairs[2] = scale(rotate(chairs[2], radians(90.f), vec3(0.0f, 1.0f, 0.0f)), vec3(0.005f, 0.005f, 0.005f));
	chairs[3] = translate(matrixView, vec3(-1.0f, 0.0f, 0.0f));														// left end
	chairs[3] = scale(rotate(chairs[3], radians(-90.f), vec3(0.0f, 1.0f, 0.0f)), vec3(0.005f, 0.005f, 0.005f));

	// chair frames - oak, like the table
	glBindTexture(GL_TEXTURE_2D, idTexWood);
	setMaterial(vec3(1.0f, 1.0f, 1.0f), vec3(0.3f, 0.3f, 0.3f), 20.0f);
	for (mat4& chair : chairs)
		table.render(0, chair);

	// chair cushions - fabric, not shiny
	glBindTexture(GL_TEXTURE_2D, idTexFabric);
	setMaterial(vec3(1.0f, 1.0f, 1.0f));
	for (mat4& chair : chairs)
		table.render(1, chair);

	// all the other objects have no texture
	glBindTexture(GL_TEXTURE_2D, idTexNone);

	// vase - blue, shiny - stands on the table top, which is 3.8 units above the floor
	setMaterial(vec3(0.2f, 0.2f, 0.8f), vec3(1.0f, 1.0f, 1.0f), 30.0f);
	m = matrixView;
	m = translate(m, vec3(0.4f, 3.8f, -0.3f));
	m = scale(m, vec3(0.17f, 0.17f, 0.17f));
	vase.render(m);

	// teapot - green, shiny - its origin is in its middle, 0.55 above its base, so y = 3.8 + 0.55
	setMaterial(vec3(0.1f, 0.6f, 0.1f), vec3(1.0f, 1.0f, 1.0f), 30.0f);
	m = matrixView;
	m = translate(m, vec3(-1.8f, 4.35f, 0.9f));
	m = rotate(m, radians(-40.f), vec3(0.0f, 1.0f, 0.0f));
	// the GLUT objects require the Model View Matrix setup - sent to the shader before rendering
	program.sendUniform("matrixModelView", m);
	glutSolidTeapot(0.7);

	// the pyramid and the chicken spin together around the pyramid's tip
	float angle = time * 45.f;		// 45 degrees per second

	// pyramid - red - upside down, its tip standing on the table top
	// read the transforms from the bottom up
	setMaterial(vec3(0.8f, 0.1f, 0.1f), vec3(0.5f, 0.5f, 0.5f), 20.0f);
	m = matrixView;
	m = translate(m, vec3(2.1f, 3.8f, 0.8f));				// 5th: put the tip on the table top
	m = rotate(m, radians(angle), vec3(0.0f, 1.0f, 0.0f));	// 4th: spin around the tip
	m = rotate(m, radians(180.f), vec3(1.0f, 0.0f, 0.0f));	// 3rd: turn it upside down
	m = scale(m, vec3(0.15f, 0.15f, 0.15f));				// 2nd: make it smaller
	m = translate(m, vec3(0.0f, -7.0f, 0.0f));				// 1st: move the tip (0, 7, 0) to the origin
	program.sendUniform("matrixModelView", m);

	// Get Attribute Locations
	GLuint attribVertex = program.getAttribLocation("aVertex");
	GLuint attribNormal = program.getAttribLocation("aNormal");

	// Enable vertex attribute arrays
	glEnableVertexAttribArray(attribVertex);
	glEnableVertexAttribArray(attribNormal);

	// Bind (activate) the vertex buffer and set the pointer to it
	glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer);
	glVertexAttribPointer(attribVertex, 3, GL_FLOAT, GL_FALSE, 0, 0);

	// Bind (activate) the normal buffer and set the pointer to it
	glBindBuffer(GL_ARRAY_BUFFER, normalBuffer);
	glVertexAttribPointer(attribNormal, 3, GL_FLOAT, GL_FALSE, 0, 0);

	// Draw triangles - using index buffer
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBuffer);
	glDrawElements(GL_TRIANGLES, 18, GL_UNSIGNED_INT, 0);

	// Disable arrays
	glDisableVertexAttribArray(attribVertex);
	glDisableVertexAttribArray(attribNormal);

	// chicken - yellow - stands on the pyramid's base and spins with it
	setMaterial(vec3(0.9f, 0.8f, 0.1f), vec3(0.3f, 0.3f, 0.3f), 20.0f);
	m = matrixView;
	m = translate(m, vec3(2.1f, 3.8f, 0.8f));				// same place as the pyramid's tip
	m = rotate(m, radians(angle), vec3(0.0f, 1.0f, 0.0f));	// same spin
	m = translate(m, vec3(0.0f, 1.05f, 0.0f));				// up to the base: pyramid height 7 x 0.15 = 1.05
	m = scale(m, vec3(0.022f, 0.022f, 0.022f));
	m = translate(m, vec3(-4.4f, 25.4f, 2.4f));				// the middle of the chicken's feet to the origin (model units)
	chicken.render(m);
}

void onRender()
{
	// these variables control time & animation
	static float prev = 0;
	float time = glutGet(GLUT_ELAPSED_TIME) * 0.001f;	// time since start in seconds
	float deltaTime = time - prev;						// time since last frame
	prev = time;										// framerate is 1/deltaTime

	// clear screen and buffers
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

	// setup the View Matrix (camera)
	_vel = clamp(_vel + _acc * deltaTime, -vec3(maxspeed), vec3(maxspeed));
	float pitch = getPitch(matrixView);
	matrixView = rotate(translate(rotate(mat4(1),
		pitch, vec3(1, 0, 0)),	// switch the pitch off
		_vel * deltaTime),		// animate camera motion (controlled by WASD keys)
		-pitch, vec3(1, 0, 0))	// switch the pitch on
		* matrixView;

	// render the scene objects
	renderScene(matrixView, time, deltaTime);

	// essential for double-buffering technique
	glutSwapBuffers();

	// proceed the animation
	glutPostRedisplay();
}

// called before window opened or resized - to setup the Projection Matrix
void onReshape(int w, int h)
{
	float ratio = w * 1.0f / h;      // we hope that h is not zero
	glViewport(0, 0, w, h);
	mat4 matrixProjection = perspective(radians(_fov), ratio, 0.02f, 1000.f);

	// Setup the Projection Matrix
	program.sendUniform("matrixProjection", matrixProjection);
}

// Handle WASDQE keys
void onKeyDown(unsigned char key, int x, int y)
{
	switch (tolower(key))
	{
	case 'w': _acc.z = accel; break;
	case 's': _acc.z = -accel; break;
	case 'a': _acc.x = accel; break;
	case 'd': _acc.x = -accel; break;
	case 'e': _acc.y = accel; break;
	case 'q': _acc.y = -accel; break;
	case '1': lamp1On = !lamp1On; break;	// switch the left lamp on/off
	case '2': lamp2On = !lamp2On; break;	// switch the right lamp on/off
	case '+': lampPower = glm::clamp(lampPower + 0.1f, 0.0f, 2.0f); break;	// brighter
	case '-': lampPower = glm::clamp(lampPower - 0.1f, 0.0f, 2.0f); break;	// dimmer
	}
}

// Handle WASDQE keys (key up)
void onKeyUp(unsigned char key, int x, int y)
{
	switch (tolower(key))
	{
	case 'w':
	case 's': _acc.z = _vel.z = 0; break;
	case 'a':
	case 'd': _acc.x = _vel.x = 0; break;
	case 'q':
	case 'e': _acc.y = _vel.y = 0; break;
	}
}

// Handle arrow keys and Alt+F4
void onSpecDown(int key, int x, int y)
{
	maxspeed = glutGetModifiers() & GLUT_ACTIVE_SHIFT ? 20.f : 4.f;
	switch (key)
	{
	case GLUT_KEY_F4:		if ((glutGetModifiers() & GLUT_ACTIVE_ALT) != 0) exit(0); break;
	case GLUT_KEY_UP:		onKeyDown('w', x, y); break;
	case GLUT_KEY_DOWN:		onKeyDown('s', x, y); break;
	case GLUT_KEY_LEFT:		onKeyDown('a', x, y); break;
	case GLUT_KEY_RIGHT:	onKeyDown('d', x, y); break;
	case GLUT_KEY_PAGE_UP:	onKeyDown('q', x, y); break;
	case GLUT_KEY_PAGE_DOWN:onKeyDown('e', x, y); break;
	case GLUT_KEY_F11:		glutFullScreenToggle();
	}
}

// Handle arrow keys (key up)
void onSpecUp(int key, int x, int y)
{
	maxspeed = glutGetModifiers() & GLUT_ACTIVE_SHIFT ? 20.f : 4.f;
	switch (key)
	{
	case GLUT_KEY_UP:		onKeyUp('w', x, y); break;
	case GLUT_KEY_DOWN:		onKeyUp('s', x, y); break;
	case GLUT_KEY_LEFT:		onKeyUp('a', x, y); break;
	case GLUT_KEY_RIGHT:	onKeyUp('d', x, y); break;
	case GLUT_KEY_PAGE_UP:	onKeyUp('q', x, y); break;
	case GLUT_KEY_PAGE_DOWN:onKeyUp('e', x, y); break;
	}
}

// Handle mouse click
void onMouse(int button, int state, int x, int y)
{
	glutSetCursor(state == GLUT_DOWN ? GLUT_CURSOR_CROSSHAIR : GLUT_CURSOR_INHERIT);
	glutWarpPointer(glutGet(GLUT_WINDOW_WIDTH) / 2, glutGet(GLUT_WINDOW_HEIGHT) / 2);
	if (button == 1)
	{
		_fov = 60.0f;
		onReshape(glutGet(GLUT_WINDOW_WIDTH), glutGet(GLUT_WINDOW_HEIGHT));
	}
}

// handle mouse move
void onMotion(int x, int y)
{
	glutWarpPointer(glutGet(GLUT_WINDOW_WIDTH) / 2, glutGet(GLUT_WINDOW_HEIGHT) / 2);

	// find delta (change to) pan & pitch
	float deltaYaw = 0.005f * (x - glutGet(GLUT_WINDOW_WIDTH) / 2);
	float deltaPitch = 0.005f * (y - glutGet(GLUT_WINDOW_HEIGHT) / 2);

	if (abs(deltaYaw) > 0.3f || abs(deltaPitch) > 0.3f)
		return;	// avoid warping side-effects

	// View = Pitch * DeltaPitch * DeltaYaw * Pitch^-1 * View;
	constexpr float maxPitch = radians(80.f);
	float pitch = getPitch(matrixView);
	float newPitch = glm::clamp(pitch + deltaPitch, -maxPitch, maxPitch);
	matrixView = rotate(rotate(rotate(mat4(1.f),
		newPitch, vec3(1.f, 0.f, 0.f)),
		deltaYaw, vec3(0.f, 1.f, 0.f)), 
		-pitch, vec3(1.f, 0.f, 0.f)) 
		* matrixView;
}

void onMouseWheel(int button, int dir, int x, int y)
{
	_fov = glm::clamp(_fov - dir * 5.f, 5.0f, 175.f);
	onReshape(glutGet(GLUT_WINDOW_WIDTH), glutGet(GLUT_WINDOW_HEIGHT));
}

int main(int argc, char **argv)
{
	// init GLUT and create Window
	glutInit(&argc, argv);
	glutInitDisplayMode(GLUT_DEPTH | GLUT_DOUBLE | GLUT_RGBA);
	glutInitWindowPosition(100, 100);
	glutInitWindowSize(1280, 720);
	glutCreateWindow("3DGL Scene: First Example");

	// init glew
	GLenum err = glewInit();
	if (GLEW_OK != err)
	{
		C3dglLogger::log("GLEW Error {}", (const char*)glewGetErrorString(err));
		return 0;
	}
	C3dglLogger::log("Using GLEW {}", (const char*)glewGetString(GLEW_VERSION));

	// register callbacks
	glutDisplayFunc(onRender);
	glutReshapeFunc(onReshape);
	glutKeyboardFunc(onKeyDown);
	glutSpecialFunc(onSpecDown);
	glutKeyboardUpFunc(onKeyUp);
	glutSpecialUpFunc(onSpecUp);
	glutMouseFunc(onMouse);
	glutMotionFunc(onMotion);
	glutMouseWheelFunc(onMouseWheel);

	C3dglLogger::log("Vendor: {}", (const char *)glGetString(GL_VENDOR));
	C3dglLogger::log("Renderer: {}", (const char *)glGetString(GL_RENDERER));
	C3dglLogger::log("Version: {}", (const char*)glGetString(GL_VERSION));
	C3dglLogger::log("");

	// init light and everything � not a GLUT or callback function!
	if (!init())
	{
		C3dglLogger::log("Application failed to initialise\r\n");
		return 0;
	}

	// enter GLUT event processing cycle
	glutMainLoop();

	return 1;
}

