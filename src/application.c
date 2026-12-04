#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>	//sin/cos /M_PI
#include <string.h> //memcpy

#include "stb_perlin.h"

#ifdef __EMSCRIPTEN__
	#include <emscripten.h>
#endif

#ifndef __EMSCRIPTEN__
	#define EMSCRIPTEN_KEEPALIVE
	#define EM_ASM_(...)
	#define EM_ASM(...)
	#define emscripten_run_script
#endif

#include "window.h"
#include "simulation.h"
#include "css_profile.h"
#include "camera.h"
#include "render.h"
#include "globals.h"



#ifndef APP_NAME //These should be defined in the makefile
	#define APP_NAME "0"
	#define APP_VER_MAJOR 0
	#define APP_VER_MINOR 0
	#define APP_VER_BUILD 0
#endif


// Link -lgdi32 -lSDL2_ttf -lSDL2 -lm -lSDL2_image

#ifndef M_PI
	#define M_PI 3.14159265358979323846
#endif

#define DEG2RAD(x) ((x)*(M_PI/180.f))
#define RAD2DEG(x) ((x)*(180.f/M_PI))

// #define DEBUG // on: profiler overlay, fps title, ESC quits

#ifdef DEBUG
	#ifndef CSS_PROFILE_H_
		#define PROFILE(x) x
	#endif
#else /*DEBUG*/
	#ifdef PROFILE
		#undef PROFILE
	#endif
		#define PROFILE(x) x
#endif /*DEBUG*/

int NEWFEATURE = 1;
float newFloat = 0.79f;



#define windowSizeX 800	
#define windowSizeY 800
#define rendererSizeX 800
#define rendererSizeY 800


void drawUI(Layer layer);
static void init();


struct{
	float simSpeed;
} program = {
	.simSpeed = 10.f
    };

struct{
	int screenX;
	int screenY;
	int worldX;
	int worldY;
	float worldVelX;
	float worldVelY;
	enum
	{
		TOOL_WATER = 1,
		TOOL_SAND = 2,
		TOOL_STONE = 3,
		TOOL_LAVA = 4,
		TOOL_MIST = 5,
		TOOL_FOAM = 6,
		TOOL_WIND = 7,
		TOOL_ERODE = 8,
		TOOL_WETMAP = 9
	} tool;
	float radius;
	float amount;
    struct{
        struct{
            float min;
            float max;
        }radius;
    }limits;
} cursor = {
    .tool = TOOL_WATER,
    .limits.radius.max = 100.f,
    .limits.radius.min = 5.f
    };


camera_t g_cam = {
    .limits.zoomMax = 0.5f,
    .limits.zoomMin = 0.03f,
    .limits.yMax = 1000.f,
    .limits.yMin = -1000.f,
	.limits.xMax = 1000.f,	
	.limits.xMin = -1000.f
};



Map map;


RenderMapBuffer renderMapBuffer;


typedef struct{
	float x;
	float y;
	float sand;
	float detail;
	float maxHeight;
	struct{
		int autoGenerate : 1;
	};
}TerrainGen;

TerrainGen terrainGen = {
	.autoGenerate = 0,
	.maxHeight = 100.f,
	.detail = 1.f,
	.sand = 0.5f,
	.x = 0.f,
	.y = 0.f
};


#define FOAMSPAWNER_MAX (1000)
int foamSpawnerHead = 0;
struct{
	vec2f_t pos;
	float amount;
}foamSpawner[FOAMSPAWNER_MAX] = {
	// {},{.pos.x = 100, .pos.y = 100, .amount = 1000.f}
};

//Function prototypes from terrainGeneration.c
void generateTerrain(float maxHeight, float detail, float sand, float xOffset, float yOffset, int mapW, int mapH, Map* map);
void erode(int w, int h, float* stone, float* sand);
void generateStreamTerrain(int w, int h, Map* map, float seed);
void generateBeachTerrain(int w, int h, Map* map, float seed, float seaLevel);

// Scenario maps keep driving the water after generation: a river source, or sea waves
static struct {
	enum { SCN_NONE, SCN_STREAM, SCN_BEACH } type;
	float seaLevel;
	float time;
	int sourceX, sourceY; // where the river starts
} scenario = { .type = SCN_NONE, .seaLevel = 14.f };
void oldErode(int w, int h, float* stone, float* sand);




float totalFoamLevel;
float totalSandLevel;
float totalSusSedLevel;
float totalStoneLevel;
float totalWaterLevel;
float totalMistLevel;
float totalLavaLevel;
Layer backgroundLayer;
Layer botLayer;
Layer midLayer;
Layer uiLayer;


extern argb_t* background; //Declared in render.c, needed here for transparent mist agains edge of map


//Functions

EMSCRIPTEN_KEEPALIVE
void selectToolStone()
{
	cursor.tool = TOOL_STONE;
	printf("Stone\n");
}
EMSCRIPTEN_KEEPALIVE
void selectToolSand()
{
	cursor.tool = TOOL_SAND;
	printf("Sand\n");
}
EMSCRIPTEN_KEEPALIVE
void selectToolWater()
{
	cursor.tool = TOOL_WATER;
	printf("water\n");
}
EMSCRIPTEN_KEEPALIVE
void selectToolLava()
{
	cursor.tool = TOOL_LAVA;
	printf("Lava\n");
}
EMSCRIPTEN_KEEPALIVE
void selectToolMist()
{
	cursor.tool = TOOL_MIST;
	printf("Mist\n");
}
EMSCRIPTEN_KEEPALIVE
void selectToolFoam()
{
	cursor.tool = TOOL_FOAM;
	printf("Foam\n");
}
EMSCRIPTEN_KEEPALIVE
void changeToolRadius(float radius)
{
	cursor.radius = radius;
	printf("radius %f\n", cursor.radius);
}
EMSCRIPTEN_KEEPALIVE
void changeToolAmount(float amount)
{
	cursor.amount = amount;
	printf("amount %f\n", cursor.amount);
}
EMSCRIPTEN_KEEPALIVE
void changeMapGenDetail(float detail)
{
	terrainGen.detail = detail;
	if(terrainGen.autoGenerate)
	{
		scenario.type = SCN_NONE; generateTerrain(terrainGen.maxHeight, terrainGen.detail, terrainGen.sand, terrainGen.x, terrainGen.y, map.w, map.h, &map);
	}
}
EMSCRIPTEN_KEEPALIVE
void changeSandHeight(float sand)
{
	terrainGen.sand = sand;
	if(terrainGen.autoGenerate)
	{
		scenario.type = SCN_NONE; generateTerrain(terrainGen.maxHeight, terrainGen.detail, terrainGen.sand, terrainGen.x, terrainGen.y, map.w, map.h, &map);
	}
}
static void afterNewMap()
{
	memset(map.foamLevel, 0, sizeof(map.foamLevel));
	memset(map.susSed, 0, sizeof(map.susSed));
	memset(map.wetMap, 0, sizeof(map.wetMap));
	map.flags.updateShadowMap = 1;
	map.flags.updateColorMap = 1;
}
EMSCRIPTEN_KEEPALIVE
void generateStreamMap()
{
	scenario.type = SCN_STREAM;
	scenario.time = 0.f;
	generateStreamTerrain(map.w, map.h, &map, (float)(rand() % 1000) * 0.37f);
	// the river starts at the lowest ground near the back corner
	float best = 1e9f;
	for (int y = 6; y < 50; y++) for (int x = 6; x < 50; x++){
		if (x + y > 56) continue;
		float g = map.stone[x + y * map.w] + map.sand[x + y * map.w];
		if (g < best) { best = g; scenario.sourceX = x; scenario.sourceY = y; }
	}
	afterNewMap();
}
EMSCRIPTEN_KEEPALIVE
void generateBeachMap()
{
	scenario.type = SCN_BEACH;
	scenario.time = 0.f;
	generateBeachTerrain(map.w, map.h, &map, (float)(rand() % 1000) * 0.37f, scenario.seaLevel);
	afterNewMap();
}
EMSCRIPTEN_KEEPALIVE
void generateMap()
{
	scenario.type = SCN_NONE; generateTerrain(terrainGen.maxHeight, terrainGen.detail, terrainGen.sand, terrainGen.x, terrainGen.y, map.w, map.h, &map);
}
EMSCRIPTEN_KEEPALIVE
void setAutoGenerate(int yesPleaseDoThat)
{
	if(yesPleaseDoThat) printf("Auto generate on\n");
	else printf("Auto generate off\n");
	terrainGen.autoGenerate = yesPleaseDoThat;
}
EMSCRIPTEN_KEEPALIVE
void setmapGenX(int x)
{
	terrainGen.x = x;
	if(terrainGen.autoGenerate)
	{
		scenario.type = SCN_NONE; generateTerrain(terrainGen.maxHeight, terrainGen.detail, terrainGen.sand, terrainGen.x, terrainGen.y, map.w, map.h, &map);
	}
}
EMSCRIPTEN_KEEPALIVE
void setmapGenY(int y)
{
	terrainGen.y = y;
	if(terrainGen.autoGenerate)
	{
		scenario.type = SCN_NONE; generateTerrain(terrainGen.maxHeight, terrainGen.detail, terrainGen.sand, terrainGen.x, terrainGen.y, map.w, map.h, &map);
	}
}




static void updateInput(){
	cursor.screenX = mouse.pos.x;
	cursor.screenY = mouse.pos.y;
	vec2f_t pos = screen2world(cursor.screenX, cursor.screenY, g_cam);
	cursor.worldVelX = (pos.x - (float)cursor.worldX) * window.time.dTime;
	cursor.worldVelY = (pos.y - (float)cursor.worldY) * window.time.dTime;
	cursor.worldX = pos.x;
	cursor.worldY = pos.y;

	if (mouse.left == eKEY_HELD || mouse.right == eKEY_HELD){
        float add = ((mouse.left) ? 1 : 0) + ((mouse.right) ? -1 : 0); //If left is pressed we add by 1, if right is pressed we subtract by 1, if both then they cancel out to 0

		float sigma = cursor.radius / 4.f; // Width of distribution
		float s = 2.f * sigma * sigma; //Standard deviation I think

		float radius = cursor.radius;
		for (int y = cursor.worldY - radius; y <= cursor.worldY + radius; y++){
			for (int x = cursor.worldX - radius; x <= cursor.worldX + radius; x++){
				float r = sqrtf((x - cursor.worldX) * (x - cursor.worldX) + (y - cursor.worldY) * (y - cursor.worldY));
				if (r > radius){ continue; } //Skip if outside of cursor cirlce radius



				switch (cursor.tool){
				case TOOL_WATER:
					if (r > radius / 4){ continue; } //Fluids need smaller circle or we get a huge area of this fluid
					if (x > 2 && y > 2 && x < map.w - 2 && y < map.h - 2)
					{
						map.water[(x) + (y) * map.w].depth = maxf(map.water[(x) + (y) * map.w].depth + add * cursor.radius * cursor.radius * cursor.amount * expf(-(r * r) / (s)) / (M_PI * s) * window.time.dTime, 0.f);
                        map.present[(x) + (y) * map.w].water = 1;
						if (add > 0 && map.foamLevel[(x) + (y) * map.w] < 5.f) map.foamLevel[(x) + (y) * map.w] += 1.5f * cursor.amount * expf(-(r * r) / (s)) * window.time.dTime; // splash, capped
					}
					break;
				case TOOL_SAND:
					if (x > 1 && y > 1 && x < map.w - 1 && y < map.h - 1){
						map.sand[(x) + (y) * map.w] = maxf(map.sand[(x) + (y) * map.w] + add * cursor.radius * cursor.radius * cursor.amount * expf(-(r * r) / (s)) / (M_PI * s) * window.time.dTime, 0.f);
					}
					break;
				case TOOL_STONE:
					if (x > 0 && y > 0 && x < map.w - 0 && y < map.h - 0){
						map.stone[(x) + (y) * map.w] = maxf(map.stone[(x) + (y) * map.w] + add * cursor.radius * cursor.radius * cursor.amount * expf(-(r * r) / (s)) / (M_PI * s) * window.time.dTime, 0.f);
					}
					break;
				case TOOL_FOAM:
					if (x > 2 && y > 2 && x < map.w - 2 && y < map.h - 2){
						if(map.present[(x) + (y) * map.w].lava){
							map.lavaFoamLevel[(x) + (y) * map.w] = maxf(map.lavaFoamLevel[(x) + (y) * map.w] + add * cursor.radius * cursor.radius * cursor.amount * expf(-(r * r) / (s)) / (M_PI * s) * window.time.dTime, 0.f);
						}else{
							map.foamLevel[(x) + (y) * map.w] = maxf(map.foamLevel[(x) + (y) * map.w] + add * cursor.radius * cursor.radius * cursor.amount * expf(-(r * r) / (s)) / (M_PI * s) * window.time.dTime, 0.f);
						}
					}
					break;
                case TOOL_WIND:
					if (x > 2 && y > 2 && x < map.w - 2 && y < map.h - 2){
						// map.water.up[(x) + (y) * map.w] += 10.f * add * cursor.radius * cursor.radius * cursor.amount * expf(-(r * r) / (s)) / (M_PI * s) * window.time.dTime;
						// map.water.down[(x) + (y) * map.w] -= 10.f * add * cursor.radius * cursor.radius * cursor.amount * expf(-(r * r) / (s)) / (M_PI * s) * window.time.dTime;
						map.mist[(x) + (y) * map.w].up += 10.f * add * cursor.radius * cursor.radius * cursor.amount * expf(-(r * r) / (s)) / (M_PI * s) * window.time.dTime;
						map.mist[(x) + (y) * map.w].down -= 10.f * add * cursor.radius * cursor.radius * cursor.amount * expf(-(r * r) / (s)) / (M_PI * s) * window.time.dTime;
					}
					break;
                case TOOL_MIST:
					if (r > radius / 4){ continue; } //Fluids need smaller circle or we get a huge area of this fluid
					if (x > 2 && y > 2 && x < map.w - 2 && y < map.h - 2){
						map.mist[(x) + (y) * map.w].depth = maxf(map.mist[(x) + (y) * map.w].depth + add * cursor.radius * cursor.radius * cursor.amount * expf(-(r * r) / (s)) / (M_PI * s) * window.time.dTime, 0.f);
                        map.present[(x) + (y) * map.w].mist = 1;
					}
					break;
				case TOOL_LAVA:
					if (r > radius / 4){ continue; } //Fluids need smaller circle or we get a huge area of this fluid
					if (x > 2 && y > 2 && x < map.w - 2 && y < map.h - 2){
						map.lava[(x) + (y) * map.w].depth = maxf(map.lava[(x) + (y) * map.w].depth + add * cursor.radius * cursor.radius * cursor.amount * expf(-(r * r) / (s)) / (M_PI * s) * window.time.dTime, 0.f);
                        map.present[(x) + (y) * map.w].lava = 1;
					}
					break;
				case TOOL_WETMAP:
					if (r > radius / 4){ continue; } 
					if (x > 2 && y > 2 && x < map.w - 2 && y < map.h - 2)
					{
						map.wetMap[(x) + (y) * map.w] += add;;
					}
					break;
				default:

					break;
				}
			}
		}
	}


	if (key.A == eKEY_HELD){
		cam_pan(&g_cam, -300.f * window.time.dTime, 0.f);
	}
	if (key.D == eKEY_HELD){
		cam_pan(&g_cam, 300.f * window.time.dTime, 0.f);
	}
	if (key.W == eKEY_HELD){
		cam_pan(&g_cam, 0.f, -450.f * window.time.dTime);
	}
	if (key.S == eKEY_HELD){
		cam_pan(&g_cam, 0.f, 450.f * window.time.dTime);
	}
	if (key.R == eKEY_HELD){
		cam_zoom(&g_cam, 1.f  * window.time.dTime);
	}
	if (key.F == eKEY_HELD){
        cam_zoom(&g_cam, -1.f  * window.time.dTime);
	}
	if (key.Q == eKEY_HELD){
		float angle = 64.f * M_PI / 180.f;
		cam_rot(&g_cam, -angle * window.time.dTime);
	}
	if (key.E == eKEY_HELD){
		float angle = 64.f * M_PI / 180.f;
		cam_rot(&g_cam, angle * window.time.dTime);
	}


	if (key.num1 == eKEY_PRESSED){
		cursor.tool = TOOL_STONE;
		EM_ASM(Stone.checked = true;);
	}

	if (key.num2 == eKEY_PRESSED){
		cursor.tool = TOOL_SAND;
		EM_ASM(Sand.checked = true;);
	}

	if (key.num3 == eKEY_PRESSED){
		cursor.tool = TOOL_WATER;
		EM_ASM(Water.checked = true;);
	}

    if (key.num4 == eKEY_PRESSED){
		cursor.tool = TOOL_LAVA;
		EM_ASM(Lava.checked = true;);
	}    

    if (key.num5 == eKEY_PRESSED){
		cursor.tool = TOOL_MIST;
		EM_ASM(Mist.checked = true;);
	}

	if (key.num6 == eKEY_PRESSED){
		cursor.tool = TOOL_FOAM;
		EM_ASM(Foam.checked = true;);
	}    

	if (key.num7 == eKEY_PRESSED){
		cursor.tool = TOOL_WIND;
	}

	
	if (key.num9 == eKEY_PRESSED){
		cursor.tool = TOOL_WETMAP;
	}



	if(mouse.dWheel){
		if(key.shiftLeft == eKEY_HELD){
			newFloat += 0.01f * mouse.dWheel;
			printf("%f\n",newFloat);
            // cam_zoom(&g_cam, mouse.dWheel);

		}else if(key.ctrlLeft == eKEY_HELD){
			cursor.amount += mouse.dWheel;
			cursor.amount = clampf(cursor.amount, 1.f, 10.f);
			EM_ASM_({
				toolAmountAmount.value = $0;
				toolAmountSlider.value = $0;
			}, cursor.amount);
		}else{
			cursor.radius += mouse.dWheel;
			cursor.radius = clampf(cursor.radius, cursor.limits.radius.min, cursor.limits.radius.max);
			EM_ASM_({
				toolRadiusAmount.value = $0;
				toolRadiusSlider.value = $0;
			},cursor.radius);
		}

		

		// printf("sunAngleTest: %f\n", sunAngleTest);
	}

	if (key.M == eKEY_HELD){
		map.sunAngle += 0.45f * window.time.dTime;
		map.sunAngle = fmodf(map.sunAngle, 2 * M_PI);
		if (map.sunAngle < 0.f)
		{
			map.sunAngle += 2 * M_PI;
		}
	}

	if (key.N == eKEY_HELD){
		map.sunAngle -= 0.45f * window.time.dTime;
		map.sunAngle = fmodf(map.sunAngle, 2 * M_PI);
		if (map.sunAngle < 0.f)
		{
			map.sunAngle += 2 * M_PI;
		}
	}


	if (key.B == eKEY_PRESSED)
	{
		// Temporary map reset, will allocate more memory so it's not a good solution
		init();
	}

	if (key.I == eKEY_HELD){
		for(int i=0;i<1;i++){
			erode(map.w, map.h, map.stone, map.sand);
		}
	}

	if (key.L == eKEY_PRESSED){
		NEWFEATURE = (NEWFEATURE) ? 0 : 1;
		printf("NEWFATURE %s\n", NEWFEATURE ? "ON" : "OFF");
	}

	//Spawn a volcano
	for(int y = map.h/2-1; y < map.h/2+1; y++)
	{
		for(int x = map.w/2-10; x < map.w/2+10; x++)
		{
			// map.lava[(x) + (y) * map.w].depth += 1.0f;
		}
	}


#ifdef DEBUG
	if (key.ESC == eKEY_HELD){
		window.closeWindow = true;
	}
#endif

}


// ---------------------------------------------------------------------------
// Time of day, sun/moon, sky and lighting
// ---------------------------------------------------------------------------
float timeOfDay = 8.f;               // hours, 0-24
float daySpeed = 24.f / 600.f;       // hours per real second: a full day takes 10 minutes

typedef struct { float x, y, z; } v3;
static struct {
	v3 dir;        // unit vector toward the sun (or moon at night), z up
	v3 sunColor;   // direct light colour * intensity
	v3 ambient;    // sky light colour * intensity
	v3 glowColor;  // lava light colour
	float night;   // 0 day .. 1 night
} light;

static float smooth01(float e0, float e1, float x){ float t = clampf((x - e0) / (e1 - e0), 0.f, 1.f); return t * t * (3.f - 2.f * t); }
static v3 v3lerp(v3 a, v3 b, float t){ return (v3){a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t}; }
static v3 v3scale(v3 a, float k){ return (v3){a.x * k, a.y * k, a.z * k}; }
static argb_t v3argb(v3 c){ return rgb((int)clampf(c.x, 0.f, 255.f), (int)clampf(c.y, 0.f, 255.f), (int)clampf(c.z, 0.f, 255.f)); }

EMSCRIPTEN_KEEPALIVE
void setTimeOfDay(float hours)
{
	timeOfDay = fmodf(fmodf(hours, 24.f) + 24.f, 24.f);
	map.flags.updateShadowMap = 1;
}
EMSCRIPTEN_KEEPALIVE
float getTimeOfDay()
{
	return timeOfDay;
}

static void updateSun()
{
	float dayAngle = (timeOfDay - 6.f) / 12.f * (float)M_PI; // 0 sunrise, PI/2 noon, PI sunset
	float s = sinf(dayAngle);                                 // >0 day, <0 night
	float elev = s * DEG2RAD(48.f); // lower sun: longer shadows, like Stable
	float az = DEG2RAD(-30.f) + dayAngle;
	float e = elev, a = az;
	if (elev < 0.f) { e = -elev * 0.9f; a = az + (float)M_PI; } // moon on the opposite side
	e = maxf(e, DEG2RAD(5.f));
	light.dir = (v3){cosf(a) * cosf(e), sinf(a) * cosf(e), sinf(e)};

	float day = smooth01(-0.12f, 0.22f, s);                       // 0 night .. 1 day
	float golden = (1.f - smooth01(0.0f, 0.42f, fabsf(s))) * smooth01(-0.2f, 0.0f, s); // warm light near the horizon
	v3 noonSun = {1.06f, 0.95f, 0.80f}, lowSun = {1.00f, 0.56f, 0.28f}, moon = {0.42f, 0.52f, 0.75f};
	if (s > -0.02f) light.sunColor = v3scale(v3lerp(noonSun, lowSun, golden), 1.05f * smooth01(-0.04f, 0.10f, s));
	else            light.sunColor = v3scale(moon, 0.38f * smooth01(0.02f, 0.25f, -s));
	v3 dayAmb = {0.40f, 0.42f, 0.48f}, nightAmb = {0.11f, 0.14f, 0.24f}, duskAmb = {0.55f, 0.42f, 0.45f};
	light.ambient = v3lerp(v3lerp(nightAmb, dayAmb, day), duskAmb, golden * 0.55f);
	light.glowColor = (v3){1.0f, 0.42f, 0.12f};
	light.night = 1.f - day;

	// Sky gradient (top of screen, horizon). Day colours are the original ones.
	v3 dayTop = {25, 47, 56},  dayBot = {222, 245, 254};
	v3 duskTop = {44, 38, 66}, duskBot = {255, 168, 112};
	v3 nightTop = {4, 7, 16},  nightBot = {22, 30, 54};
	v3 top = v3lerp(v3lerp(nightTop, dayTop, day), duskTop, golden * 0.8f);
	v3 bot = v3lerp(v3lerp(nightBot, dayBot, day), duskBot, golden * 0.9f);
	skyTop = v3argb(top);
	skyBottom = v3argb(bot);
}

// Separable box blur with clamped edges (radius r)
static void boxBlur(const float* in, float* out, float* tmp, int w, int h, int r)
{
	float k = 1.f / (2 * r + 1);
	for (int y = 0; y < h; y++){
		float acc = 0.f;
		for (int i = -r; i <= r; i++) acc += in[clampi(i, 0, w - 1) + y * w];
		for (int x = 0; x < w; x++){
			tmp[x + y * w] = acc * k;
			acc += in[clampi(x + r + 1, 0, w - 1) + y * w] - in[clampi(x - r, 0, w - 1) + y * w];
		}
	}
	for (int x = 0; x < w; x++){
		float acc = 0.f;
		for (int i = -r; i <= r; i++) acc += tmp[x + clampi(i, 0, h - 1) * w];
		for (int y = 0; y < h; y++){
			out[x + y * w] = acc * k;
			acc += tmp[x + clampi(y + r + 1, 0, h - 1) * w] - tmp[x + clampi(y - r, 0, h - 1) * w];
		}
	}
}

static float rippleSlope[MAPW * MAPH]; // fixed wind-ripple slope on sand (lighting only), built once
static float causticMap[MAPW * MAPH];  // caustic brightness under water, refreshed every 100 ms
static float sunVis[MAPW * MAPH];   // 0 in shadow .. 1 lit, soft edges
static float aoMap[MAPW * MAPH];    // ambient occlusion 0.4 .. 1
static float lavaGlow[MAPW * MAPH]; // how much lava light reaches a tile
static float surf[MAPW * MAPH];     // solid + liquid surface height (no mist)
static float blurA[MAPW * MAPH], blurB[MAPW * MAPH];

/**
 * @brief Soft sun shadows, ambient occlusion and lava glow. Runs every 100 ms.
 */
static void generateShadowMap()
{
	map.flags.updateShadowMap = 0;
	int w = map.w, h = map.h;

	float maxH = 0.f;
	for (int i = 0; i < w * h; i++){
		surf[i] = map.stone[i] + map.sand[i] + map.water[i].depth + map.lava[i].depth;
		maxH = maxf(maxH, surf[i]);
	}

	// Soft shadows: march from each tile toward the sun, keep the closest miss (penumbra)
	float len = sqrtf(light.dir.x * light.dir.x + light.dir.y * light.dir.y);
	float dx = light.dir.x / len, dy = light.dir.y / len, rise = light.dir.z / len;
	for (int y = 0; y < h; y++){
		for (int x = 0; x < w; x++){
			float h0 = surf[x + y * w] + 0.3f, vis = 1.f;
			for (float t = 1.f; t < 400.f; t += maxf(1.f, t * 0.12f)){
				float rayH = h0 + rise * t;
				if (rayH > maxH) break;
				int sx = (int)(x + dx * t), sy = (int)(y + dy * t);
				if (sx < 0 || sy < 0 || sx >= w || sy >= h) break;
				vis = minf(vis, 6.f * (rayH - surf[sx + sy * w]) / t);
				if (vis <= 0.f) { vis = 0.f; break; }
			}
			sunVis[x + y * w] = vis;
		}
	}

	// Ambient occlusion: tiles below their surroundings get less sky light
	boxBlur(surf, blurA, blurB, w, h, 6);
	for (int i = 0; i < w * h; i++){
		aoMap[i] = clampf(1.f - maxf(blurA[i] - surf[i], 0.f) * 0.05f, 0.45f, 1.f);
	}

	static int rippleReady = 0;
	if (!rippleReady){
		rippleReady = 1;
		for (int y = 0; y < h; y++) for (int x = 0; x < w; x++){
			// wavy crests across the wind, warped by noise so they don't look ruled
			float warp = stb_perlin_noise3(x * 0.04f, y * 0.04f, 3.7f, 0, 0, 0) * 9.f + stb_perlin_noise3(x * 0.15f, y * 0.15f, 1.3f, 0, 0, 0) * 1.5f;
			float ph = (x * 0.62f + y * 0.38f) * 1.7f + warp;
			float amp = 0.045f * clampf(0.5f + 0.8f * stb_perlin_noise3(x * 0.03f, y * 0.03f, 9.1f, 0, 0, 0), 0.f, 1.f);
			rippleSlope[x + y * w] = cosf(ph) * amp * 1.7f;
		}
	}
	// Caustics: ridged noise gives thin bright wandering lines like light focused by surface ripples
	float ct = (float)fmod(getWindowTime(), 10000.0) * 0.35f;
	for (int y = 0; y < h; y++) for (int x = 0; x < w; x++){
		int i = x + y * w;
		float d = map.water[i].depth;
		if (d <= 0.05f || d >= 12.f) { causticMap[i] = 0.f; continue; }
		// network of thin lines from two drifting ridged layers at different scales
		float c = 1.f - fabsf(stb_perlin_noise3(x * 0.16f, y * 0.16f, ct, 0, 0, 0));
		float c2 = 1.f - fabsf(stb_perlin_noise3(x * 0.23f + 17.f, y * 0.23f, ct * 1.3f + 5.f, 0, 0, 0));
		float net = powf(c, 9.f) * 0.7f + powf(c2, 12.f) * 0.5f + powf(c * c2, 6.f);
		// real focusing: a wave crest acts like a lens (surface curving down around it focuses sunlight)
		float sC = map.height[i] + d, curv = 0.f;
		if (x > 1 && y > 1 && x < w - 2 && y < h - 2 && map.water[i-1].depth > 0.05f && map.water[i+1].depth > 0.05f && map.water[i-w].depth > 0.05f && map.water[i+w].depth > 0.05f)
			curv = 4.f * sC - (map.height[i-1] + map.water[i-1].depth + map.height[i+1] + map.water[i+1].depth + map.height[i-w] + map.water[i-w].depth + map.height[i+w] + map.water[i+w].depth);
		causticMap[i] = (net + clampf(curv * 3.f, 0.f, 1.2f)) * sunVis[i];
	}

	// Lava glow: blurred lava presence, two passes for a smooth falloff
	for (int i = 0; i < w * h; i++) blurA[i] = minf(map.lava[i].depth, 1.5f);
	boxBlur(blurA, lavaGlow, blurB, w, h, 9);
	boxBlur(lavaGlow, blurA, blurB, w, h, 9);
	memcpy(lavaGlow, blurA, sizeof(lavaGlow));

	for (int i = 0; i < w * h; i++) map.shadow[i] = sunVis[i];
}


argb_t getTileColorMist(Map* mapPtr, int x, int y, int ys, vec2f_t upVec)
{
    argb_t argb = rgb(255,0,0);
    int mapW = mapPtr->w;
    int mapH = mapPtr->h;

    float mistHeight =  mapPtr->stone[x+y*mapW] + mapPtr->sand[x+y*mapW] + mapPtr->water[x+y*mapW].depth + mapPtr->lava[x+y*mapW].depth + mapPtr->mist[x+y*mapW].depth;

	// Shoot a ray from the camera perspective down from the mist tile until it hit the ground, there sample the ground color
    float d; // How far the ray had to travel to reach the ground
	float mistDepth = 0.f; // How far the ray had to travel through mist
	float stepSize = 0.99f; // How far the ray travels each step
    for(d = 0.f; d < 300.f; d += stepSize)
	{
        int X = x + upVec.x * d; // Current x position of the ray
        int Y = y + upVec.y * d; // Current y position of the ray
		float rayHeight = mistHeight - (d * 0.79f); // Current height of the ray  //0.7071f = 1/sqrt(2)
        if(X >= 0 && X < mapW && Y >= 0 && Y < mapH)
		{

			// The ray can enter and leave masses of mist while traveling to the ground, we add mistDepth whenever the ray travel through mist
			float groundH = mapPtr->stone[X+Y*mapW] + mapPtr->sand[X+Y*mapW] + mapPtr->water[X+Y*mapW].depth + mapPtr->lava[X+Y*mapW].depth;
			if( groundH + mapPtr->mist[X+Y*mapW].depth > rayHeight )
			{
				mistDepth += stepSize;
			}

			// Detect ray collision with ground
            if( groundH > rayHeight ) // sample the ground where the ray is, not where it started
			{

                argb = lerpargb(mapPtr->argb[X+Y*mapW], mapPtr->argbBlured[X+Y*mapW], clampf(mistDepth/20.f, 0.1f, 1.f));

                break;
            }
        }
		else
		{

			int yScreen = world2screen(X, Y, g_cam).y; // Get the screen y position of the ray
            
            //If the mist is up against the wall, sample the background picture to make it appear transparent
            //I don't know why the coordinates are like this, I just tried stuff until it worked....
            // argb.r = background[window.drawSize.h - ys].r; //(102+(int)ys)>>2;//67
            // argb.g = background[window.drawSize.h - ys].g; //(192+(int)ys)>>2;//157
            // argb.b = background[window.drawSize.h - ys].b; //(229+(int)ys)>>2;//197
			argb = backgroundLayer.frameBuffer[window.drawSize.h - yScreen];

            break;

        }

    }

	// Mist opacity grows with how much mist the ray crossed; drifting noise makes it billow instead of a flat sheet
	float t = (float)fmod(getWindowTime(), 10000.0);
	float n = stb_perlin_noise3(x * 0.06f, y * 0.06f, t * 0.12f, 0, 0, 0) * 0.6f
	        + stb_perlin_noise3(x * 0.15f + 31.f, y * 0.15f, t * 0.25f, 0, 0, 0) * 0.3f;
	float thick = mistDepth * 0.035f + mapPtr->mist[x+y*mapW].depth * 0.10f;
	float alpha = clampf((1.f - expf(-thick)) * (0.9f + n), 0.05f, 0.93f);
    argb = lerpargb(argb, pallete.mist, alpha);

    return argb;
    
}



static void generateColorMap()
{
	map.flags.updateColorMap = false;


	// create normalized vector that point up on the screen but in world coorinates
	vec2f_t ftl = screen2world(0, 0, g_cam);
	vec2f_t fbl = screen2world(0, window.drawSize.h, g_cam);
	vec2f_t upVec = {ftl.x - fbl.x, ftl.y - fbl.y};
	upVec = normalizeVec2f(upVec);
	double causticTime = getWindowTime();



	for (int y = 0; y < map.h; y++)
	{
		int mapPitch = y * map.w;
		for (int x = 0; x < map.w; x++)
		{
			argb_t argb;

			//Blend between sand and stone
			argb = lerpargb(map.argbStone[x + mapPitch], map.argbSed[x + mapPitch], minf(map.sand[x + mapPitch]/2.f, 1.0f));
			
			

			if(map.present[x + mapPitch].lava)
			{
				float slopX = (map.height[(x + 1) + (y) * map.w] - map.height[(x - 1) + (y) * map.w]); //The thing at the end with makes it so if the x or y position is on the border then slopX and Y gets multiplied by 0 otherwise by 1
				float slopY = (map.height[(x) + (y + 1) * map.w] - map.height[(x) + (y - 1) * map.w]);

				float lavaHeight = map.lava[x + mapPitch].depth;
				float slopeX = map.lava[(x+1) + (y)*map.w].depth - map.lava[(x-1) + (y)*map.w].depth;
				float slopeY = map.lava[(x) + (y+1)*map.w].depth - map.lava[(x) + (y-1)*map.w].depth;
				argb.r = mini(pallete.stone.r + lavaHeight*50, pallete.lava.r) ;
				argb.g = mini(pallete.stone.g + lavaHeight*15, pallete.lava.g) ;
				argb.b = mini(pallete.stone.b + lavaHeight*5 , pallete.lava.b) ;
				
				argb = lerpargb(pallete.lava, pallete.lavaBright, minf((map.lava[x+ mapPitch].depth) / 10.f, 1.f));
				// argb = lerpargb(argb, pallete.white, minf((map.lava[x+ mapPitch].depth) / 50.f, 1.f));
				
				// if(slopeX + slopeY > 0.1 && slopeX + slopeY < 1){
				// 	argb.r += 20;
				// 	argb.g += 20;
				// 	argb.b += 20;
				// }
				// argb = pallete.red;
				// argb = lerpargb(argb, pallete.lava, minf(lavaHeight / 10.f, 1.f));

				// // highligt according to slope
				vec2f_t slopeVec = {.x = slopX + 0.000000001f, .y = slopY + 0.000000001f}; //The small addition is to prevent normalizing a zero length vector which we don't handle
				slopeVec = normalizeVec2f(slopeVec);
				
				float glare = ((slopeVec.x - upVec.x)*(slopeVec.x - upVec.x)+(slopeVec.y - upVec.y)*(slopeVec.y - upVec.y)) * ((x-3) && (y-3) && (x-map.w+3) && (y-map.h+3));
				// if(glare != glare) printf("heh\n");
				glare = minf(glare*0.05f, 1.f);

				argb = lerpargb(argb, pallete.white, glare);


				//Add foam
				if (map.lavaFoamLevel[x + mapPitch] > 0)
				{
					argb = lerpargb(argb, pallete.stone, minf(map.lavaFoamLevel[x + mapPitch] / 10.f, 1.f));
				}


				argb = lerpargb(argb, map.argbStone[x + mapPitch], minf(1.f/map.lava[x+ mapPitch].depth, 1.f));

			}
			else if(map.present[x + mapPitch].water) // Add water if present
			{
				float slopX = (map.height[(x + 1) + (y) * map.w] - map.height[(x - 1) + (y) * map.w]); 
				float slopY = (map.height[(x) + (y + 1) * map.w] - map.height[(x) + (y - 1) * map.w]);

				float wd = map.water[x + mapPitch].depth;
				// wet sand under shallow water
				argb = lerpargb(argb, pallete.black, 0.12f * minf(wd * 4.f, 1.f));
				argb = lerpargb(argb, pallete.water, 0.25f + 0.5f * (1.f - expf(-wd * 0.35f))); // tinted teal even when thin, bed still visible // clear: the bed stays visible
				argb = lerpargb(argb, pallete.waterDark, 1.f - expf(-wd * 0.022f));


				if (map.susSed[x + y * map.w] > 0)
				{
					float mud = minf(map.susSed[x + mapPitch] * 0.2f, 0.1f); // muddy water, only a hint so water stays clear
					argb.r = lerp(argb.r, pallete.sand.r, mud);
					argb.g = lerp(argb.g, pallete.sand.g, mud);
					argb.b = lerp(argb.b, pallete.sand.b, mud);
				}
				
				// Highlight according to slope
				vec2f_t slopeVec = {.x = slopX + 0.000000001f, .y = slopY + 0.000000001f}; //The small addition is to prevent normalizing a zero length vector which we don't handle
				vec2f_t slopeVecNorm = normalizeVec2f(slopeVec);
				
				float glare = ((slopeVecNorm.x - upVec.x)*(slopeVecNorm.x - upVec.x)+(slopeVecNorm.y - upVec.y)*(slopeVecNorm.y - upVec.y)) * ((x-3) && (y-3) && (x-map.w+3) && (y-map.h+3)); //The thing at the end with makes it so if the x or y position is on the border then slopX and Y gets multiplied by 0 otherwise by 1
				// if(glare != glare) printf("heh\n");
				glare = minf(glare*0.025f, 0.5f);

				argb = lerpargb(argb, pallete.white, glare);

				// Wave shape: sunlight shines through thin crests (lighter turquoise), troughs read darker
				if (x > 1 && y > 1 && x < map.w - 2 && y < map.h - 2){
					int i0 = x + mapPitch;
					float sC = map.height[i0] + wd;
					float avg = 0.25f * (map.height[i0+1] + map.water[i0+1].depth + map.height[i0-1] + map.water[i0-1].depth
					                   + map.height[i0+map.w] + map.water[i0+map.w].depth + map.height[i0-map.w] + map.water[i0-map.w].depth);
					float cv = sC - avg;
					float gxs = map.height[i0+1] + map.water[i0+1].depth - map.height[i0-1] - map.water[i0-1].depth;
					float gys = map.height[i0+map.w] + map.water[i0+map.w].depth - map.height[i0-map.w] - map.water[i0-map.w].depth;
					float depthOk = minf(wd * 0.5f, 1.f) * clampf(1.f - (fabsf(gxs) + fabsf(gys)) * 2.f, 0.f, 1.f);
					argb = lerpargb(argb, pallete.waterLight, clampf(cv * 2.5f, 0.f, 0.35f) * depthOk);
					argb = lerpargb(argb, pallete.waterDark, clampf(-cv * 1.5f, 0.f, 0.2f) * depthOk);
				}

				// Shoreline: a crisp bright line where the water's edge meets dry ground
				if (x > 1 && y > 1 && x < map.w - 2 && y < map.h - 2){
					int i0 = x + mapPitch;
					int edge = !map.present[i0+1].water + !map.present[i0-1].water + !map.present[i0+map.w].water + !map.present[i0-map.w].water;
					int edge2 = !map.present[i0+2].water + !map.present[i0-2].water + !map.present[i0+2*map.w].water + !map.present[i0-2*map.w].water;
					if (edge) argb = lerpargb(argb, pallete.foam, minf(0.45f + 0.15f * edge, 0.8f));
					else if (edge2) argb = lerpargb(argb, pallete.foam, 0.25f); // soft second row: a line, not dots
				}

				// Caustics: slow interference pattern, strongest in shallow water
				float depth = map.water[x + mapPitch].depth;
				if (depth > 0.05f && depth < 12.f)
				{
					float k = causticMap[x + mapPitch] * minf(depth * 2.f, 1.f) * (1.f - depth / 12.f) * (1.f - depth / 12.f) * (1.f - light.night);
					argb = lerpargb(argb, (argb_t){.r = 255, .g = 250, .b = 225, .a = 255}, clampf(k * 0.3f * minf(depth * 0.7f, 1.f), 0.f, 0.45f));
				}

				// I want to give a look where the water normal vector is facing the camera is lighter, unfortunately this shallow water on slopes to be light as well so I removed it until I have a better solution.
				// argb = lerpargb(argb, pallete.waterLight, clampf( ((slopeVec.x)*(slopeVec.x)+(slopeVec.y)*(slopeVec.y))  * (0.05f-glare) , 0.f, 1.f));
				
				
				//Foam at high velocity
				// float vel = (map.waterVel[x + mapPitch].x*map.waterVel[x + mapPitch].x) + (map.waterVel[x + mapPitch].y*map.waterVel[x + mapPitch].y);
				// argb = lerpargb(argb, pallete.foam, minf(vel * 0.001f, 1.f));
			}
			else if(map.wetMap[x + mapPitch] > 0)
			{
				float slopX = (map.height[(x + 1) + (y) * map.w] - map.height[(x - 1) + (y) * map.w]); 
				float slopY = (map.height[(x) + (y + 1) * map.w] - map.height[(x) + (y - 1) * map.w]);

				// Highlight according to slope
				vec2f_t slopeVec = {.x = slopX + 0.000000001f, .y = slopY + 0.000000001f}; //The small addition is to prevent normalizing a zero length vector which we don't handle
				vec2f_t slopeVecNorm = normalizeVec2f(slopeVec);
				
				float glare = ((slopeVecNorm.x - upVec.x)*(slopeVecNorm.x - upVec.x)+(slopeVecNorm.y - upVec.y)*(slopeVecNorm.y - upVec.y)) * ((x-3) && (y-3) && (x-map.w+3) && (y-map.h+3)); //The thing at the end with makes it so if the x or y position is on the border then slopX and Y gets multiplied by 0 otherwise by 1
				// if(glare != glare) printf("heh\n");
				glare = minf(glare*0.05f, 1.f);

				argb = lerpargb(argb, pallete.white, glare * map.wetMap[x + mapPitch] / 255.f);

				// Darken in proportion to wetness, wet sand is also a little more saturated
				float wet = map.wetMap[x + mapPitch] / 255.f;
				argb = lerpargb(argb, pallete.black, 0.26f * wet);
			}

			//Add foam
			if (map.foamLevel[x + mapPitch] > 0)
			{
				// break foam up with a fixed per-tile pattern so it reads as bubbles/streaks, not flat paint
				uint32_t hsh = (uint32_t)(x * 374761393u + y * 668265263u); hsh = (hsh ^ (hsh >> 13)) * 1274126177u;
				float lace = 0.55f + 0.9f * ((hsh >> 8) & 255) / 255.f;
				float fv = clampf(map.foamLevel[x + mapPitch] / 8.f * lace, 0.f, 0.92f);
				argb = lerpargb(argb, pallete.foam, fv * fv * (3.f - 2.f * fv));
			}




			map.argb[x + mapPitch] = argb;
		}
	}


	//Draw cursor
	float radius = cursor.radius;
	for (int j = -radius; j <= radius; j++){
		for (int k = -radius; k <= radius; k++){
			float r = sqrtf(k * k + j * j);
				if (r > radius / 4){ continue; } //Skip if outside of cursor cirlce radius

				int x = cursor.worldX + k;
				int y = cursor.worldY + j;
				
				if (cursor.worldX + k > 2 && cursor.worldY + j > 2 && cursor.worldX + k < map.w - 2 && cursor.worldY + j < map.h - 2){
					switch (cursor.tool)
					{
					case TOOL_WATER:
						map.argb[x + y * map.w] = lerpargb(map.argb[x + y * map.w], pallete.blue, 0.1f + 0.02f * cursor.amount);
						break;
					case TOOL_SAND:
						map.argb[x + y * map.w] = lerpargb(map.argb[x + y * map.w], pallete.yellow, 0.1f + 0.02f * cursor.amount);
						break;
					case TOOL_STONE:
						map.argb[x + y * map.w] = lerpargb(map.argb[x + y * map.w], pallete.white, 0.1f + 0.02f * cursor.amount);
						break;
					case TOOL_FOAM:
						map.argb[x + y * map.w] = lerpargb(map.argb[x + y * map.w], pallete.green, 0.1f + 0.02f * cursor.amount);
						break;
					case TOOL_MIST:
						map.argb[x + y * map.w] = lerpargb(map.argb[x + y * map.w], pallete.mist, 0.1f + 0.02f * cursor.amount);
						break;
					case TOOL_LAVA:
						map.argb[x + y * map.w] = lerpargb(map.argb[x + y * map.w], pallete.orange, 0.1f + 0.02f * cursor.amount);
						break;
					case TOOL_WIND:
						map.argb[x + y * map.w] = lerpargb(map.argb[x + y * map.w], pallete.red, 0.1f + 0.02f * cursor.amount);
						break;
					case TOOL_WETMAP:
						map.argb[x + y * map.w] = lerpargb(map.argb[x + y * map.w], pallete.black, 0.1f + 0.02f * cursor.amount);
						break;
					default:
						map.argb[x + y * map.w] = lerpargb(map.argb[x + y * map.w], pallete.black, 0.1f + 0.02f * cursor.amount);
						break;
					}
				}
		}
	}




	//CPU based blur
	// if(window.time.tick.ms100)
	// {
	// 	memcpy(map.argbBuffer, map.argb, sizeof(map.argb));
	// 	gaussBlurargb(map.argbBuffer, map.argbBlured, map.w*map.h, map.w, map.h, 10);
	// }
	
	//GPU blur
	if(window.time.tick.ms100)
	{
		static Shader blurShader = {
			.state = eSHADERSTATE_UNINITIALIZED,
			.type = eSHADERTYPE_ARGB,
			.vertexShaderSource = "src/shaders/shader.vert",
			.fragmentShaderSource = "src/shaders/blurShader.frag",
			.width = MAPW,
			.height = MAPH,
			.input.no = 1,
			.input.data[0].name = "inputDataTexture1",
			.input.data[0].ptr_argb = map.argb,
			.uniform.no = 3,
			.uniform.data[0].name = "resolution",
			.uniform.data[0].type = eUNIFROMTYPE_FLOAT_VEC2,
			.uniform.data[0].val_vec2f = {MAPW , MAPH},
			.uniform.data[1].name = "blurDirection",
			.uniform.data[1].type = eUNIFROMTYPE_INT,
			.uniform.data[1].val_i = 0,
			.uniform.data[2].name = "radius",
			.uniform.data[2].type = eUNIFROMTYPE_INT,
			.uniform.data[2].val_i = 20,
			.output.no = 1,
			.output.data[0].ptr_argb = map.argbBlured
		};

		//Run blur shader for two passes, use the output as the first as the input for the second, then reset the pointer for next loop
		blurShader.uniform.data[1].val_i = 0; // Horizontal pass
		runShader(&blurShader);
		void* tempPtr = blurShader.input.data[0].ptr_argb;
		blurShader.input.data[0].ptr_argb = blurShader.output.data[0].ptr_argb;
		blurShader.uniform.data[1].val_i = 1; //Vertical pass
		runShader(&blurShader);
		blurShader.input.data[0].ptr_argb = tempPtr;


	}
	
	// Uncomment to check result of blur shader
	// memcpy(map.argb, map.argbBlured, sizeof(map.argbBlured) / 2);
	
	for (int y = 0; y < map.h; y++)
	{
		int mapPitch = y * map.w;
		for (int x = 0; x < map.w; x++)
		{
			int i = x + mapPitch;
			int mist = map.mist[i].depth > 0;
			//Add mist if present
			map.argbBuffer[i] = mist ? getTileColorMist(&map, x, y, y, upVec) : map.argb[i];

			//Lava is emissive, everything else is lit by sun/moon, sky and nearby lava
			if(map.present[i].lava && !mist) continue;

			int xl = maxi(x - 1, 0), xr = mini(x + 1, map.w - 1), yu = maxi(y - 1, 0), yd = mini(y + 1, map.h - 1);
			v3 n = {0.f, 0.f, 1.f};
			if (!mist){
				float hx = (surf[xr + mapPitch] - surf[xl + mapPitch]) * 0.5f;
				float hy = (surf[x + yd * map.w] - surf[x + yu * map.w]) * 0.5f;
				if (map.present[i].water){
					// wider stencil on water: smooth swells instead of grid-sized ripples
					int xl2 = maxi(x - 2, 0), xr2 = mini(x + 2, map.w - 1), yu2 = maxi(y - 2, 0), yd2 = mini(y + 2, map.h - 1);
					hx = 0.5f * hx + 0.5f * (surf[xr2 + mapPitch] - surf[xl2 + mapPitch]) * 0.25f;
					hy = 0.5f * hy + 0.5f * (surf[x + yd2 * map.w] - surf[x + yu2 * map.w]) * 0.25f;
				}
				float sandAmt = clampf(map.sand[i] * 0.5f, 0.f, 1.f) * (map.present[i].water ? 0.f : 1.f);
				if (sandAmt > 0.f){
					float dr = rippleSlope[i] * sandAmt;
					hx += dr * 0.62f; hy += dr * 0.38f;
				}
				float il = 1.f / sqrtf(hx * hx + hy * hy + 1.f);
				n = (v3){-hx * il, -hy * il, il};
			}
			float ndl = maxf(n.x * light.dir.x + n.y * light.dir.y + n.z * light.dir.z, 0.f);
			float sky = aoMap[i] * (0.42f + 0.22f * n.z); // lower fill light: deeper shadows, terrain reads in 3D
			float sun = ndl * sunVis[i] * 1.0f;
			// map border tiles are stretched into the side walls: light them flat so walls don't streak
			if (x == 0 || y == 0 || x == map.w - 1 || y == map.h - 1) { sky = 0.62f; sun = 0.30f; }
			float glow = lavaGlow[i] * (0.35f + 0.9f * light.night);
			float lr = light.ambient.x * sky + light.sunColor.x * sun + light.glowColor.x * glow;
			float lg = light.ambient.y * sky + light.sunColor.y * sun + light.glowColor.y * glow;
			float lb = light.ambient.z * sky + light.sunColor.z * sun + light.glowColor.z * glow;

			float r = map.argbBuffer[i].r * lr, g = map.argbBuffer[i].g * lg, b = map.argbBuffer[i].b * lb;
			{ // richer colour: push away from grey
				float l = 0.3f * r + 0.59f * g + 0.11f * b;
				r = l + (r - l) * 1.1f; g = l + (g - l) * 1.1f; b = l + (b - l) * 1.1f;
				r = maxf(r, 0.f); g = maxf(g, 0.f); b = maxf(b, 0.f);
			}

			// Water: sky reflection at grazing angles and a sun/moon glint
			if (map.present[i].water && !mist){
				v3 v = {-upVec.x * 0.82f, -upVec.y * 0.82f, 0.57f}; // toward the camera
				float ndv = maxf(n.x * v.x + n.y * v.y + n.z * v.z, 0.f);
				float fres = 0.02f + 0.98f * powf(1.f - ndv, 5.f);
				float depthK = minf(map.water[i].depth * 0.5f, 1.f);
				float refl = minf(fres * 1.2f, 0.3f) * depthK; // modest: strong sky reflection made water look grey
				r = r + (skyBottom.r * (0.35f + 0.65f * (1.f - light.night)) - r) * refl;
				g = g + (skyBottom.g * (0.35f + 0.65f * (1.f - light.night)) - g) * refl;
				b = b + (skyBottom.b * (0.35f + 0.65f * (1.f - light.night)) - b) * refl;
				// reflect light about the normal, compare with view direction
				float k2 = 2.f * (n.x * light.dir.x + n.y * light.dir.y + n.z * light.dir.z);
				v3 rf = {k2 * n.x - light.dir.x, k2 * n.y - light.dir.y, k2 * n.z - light.dir.z};
				float spec = powf(maxf(rf.x * v.x + rf.y * v.y + rf.z * v.z, 0.f), 48.f) * sunVis[i] * depthK * 255.f * 1.4f;
				r += spec * light.sunColor.x; g += spec * light.sunColor.y; b += spec * light.sunColor.z;
			}
			map.argbBuffer[i].r = (uint8_t)clampf(r, 0.f, 255.f);
			map.argbBuffer[i].g = (uint8_t)clampf(g, 0.f, 255.f);
			map.argbBuffer[i].b = (uint8_t)clampf(b, 0.f, 255.f);
		}
	}

	//TODO: Could be optimized by pointer swap?
	for(int i=0;i<map.w*map.h;i++){
		map.argb[i] = map.argbBuffer[i];
	}
	
}


static void simulation(float dTime)
{
    int w = map.w;
    int h = map.h;


	for(int i = 0; i < FOAMSPAWNER_MAX; i++){
		if(foamSpawner[i].amount > 0.f){
			float x = foamSpawner[i].pos.x;
			float y = foamSpawner[i].pos.y;

			foamSpawner[i].pos.x += map.waterVel[(int)x + (int)y * map.w].x * dTime;
			foamSpawner[i].pos.y += map.waterVel[(int)x + (int)y * map.w].y * dTime;

			float spawnAmount = minf(foamSpawner[i].amount, 100.f * dTime);
			foamSpawner[i].amount -= spawnAmount;
			map.foamLevel[(int)x + (int)y * map.w] += spawnAmount;

		}
	}

    //foam
    //spawn foam where water is turbulent
    for(int y=1;y<h-1;y++){
        for(int x=1;x<w-1;x++){

//			float velX = map.waterVel[x+y*map.w].x;
//			float velY = map.waterVel[x+y*map.w].y;
            //curl is something, velDiff is speed difference with nearby tiles
			float curl = map.waterVel[(x+1)+y*map.w].y - map.waterVel[(x-1)+y*map.w].y - map.waterVel[x+(y+1)*map.w].x + map.waterVel[x+(y-1)*map.w].y;
            float velDiff = map.waterVel[x+y*w].x*2 - map.waterVel[(x-1)+(y)*w].x - map.waterVel[(x+1)+(y)*w].x + map.waterVel[x+y*w].y*2 - map.waterVel[x+(y-1)*w].y - map.waterVel[x+(y+1)*w].y;
            float deltaV = (map.water[(x-1)+(y)*MAPW].right + map.water[(x)+(y+1)*MAPW].down + map.water[(x+1)+(y)*MAPW].left + map.water[(x)+(y-1)*MAPW].up - (map.water[(x)+(y)*MAPW].right + map.water[(x)+(y)*MAPW].down + map.water[(x)+(y)*MAPW].left + map.water[(x)+(y)*MAPW].up));

            float wdep = map.water[x+y*w].depth;
            float vx = map.waterVel[x+y*w].x, vy = map.waterVel[x+y*w].y;
            float speed = sqrtf(vx*vx + vy*vy);
            int nearDrivenEdge = scenario.type != SCN_NONE && (x > w - 14 || y > h - 14); // forced sea/drain edge, not real surf
            if (wdep > 0.02f && !nearDrivenEdge) {
                // fast shallow water breaks (rapids, wave fronts on a beach), converging/churning water foams
                float breaking = maxf(speed - 10.f, 0.f) * 0.6f * minf(2.f / (wdep + 0.5f), 1.5f);
                float churn = maxf(fabsf(velDiff) - 8.f, 0.f) * 0.15f;
                // whitecaps: a crest that gets too steep (or too tall for the depth under it) spills over
                float sC = map.height[x+y*w] + wdep;
                float gx = (map.height[x+1+y*w] + map.water[x+1+y*w].depth - map.height[x-1+y*w] - map.water[x-1+y*w].depth) * 0.5f;
                float gy = (map.height[x+(y+1)*w] + map.water[x+(y+1)*w].depth - map.height[x+(y-1)*w] - map.water[x+(y-1)*w].depth) * 0.5f;
                float crest = sC - 0.25f * (map.height[x+1+y*w] + map.water[x+1+y*w].depth + map.height[x-1+y*w] + map.water[x-1+y*w].depth
                                         + map.height[x+(y+1)*w] + map.water[x+(y+1)*w].depth + map.height[x+(y-1)*w] + map.water[x+(y-1)*w].depth);
                (void)gx; (void)gy;
                float steep = crest / maxf(wdep, 0.3f) * 6.f; // peaked relative to the depth under it (a plain downhill slope isn't a crest)
                float whitecap = (crest > 0.f && wdep > 0.5f && sqrtf(gx*gx + gy*gy) < 0.15f && // waves on open (level) water, not the steps of a downhill current
                                   map.water[x-1+y*w].depth > 0.02f && map.water[x+1+y*w].depth > 0.02f
                                  && map.water[x+(y-1)*w].depth > 0.02f && map.water[x+(y+1)*w].depth > 0.02f) ? maxf(steep - 0.22f, 0.f) * 30.f : 0.f;
                // shore break: the leading edge of a swash sheet churns into a foam line that is left on the sand
                // only water running *onto* dry ground counts, not a river sliding along its bank
                float tx = (map.water[x+1+y*w].depth < 0.02f) - (map.water[x-1+y*w].depth < 0.02f);
                float ty = (map.water[x+(y+1)*w].depth < 0.02f) - (map.water[x+(y-1)*w].depth < 0.02f);
                float onto = vx * tx + vy * ty;
                float shore = (wdep < 0.8f && !nearDrivenEdge) ? maxf(onto - 1.f, 0.f) * 2.5f : 0.f;
                map.foamLevel[x+y*w] += (breaking + churn + whitecap + shore) * 0.6f * dTime;
                map.foamLevel[x+y*w] -= map.foamLevel[x+y*w] * 0.35f * dTime;  // bubbles pop
            } else {
                // left on the sand by the backwash: foam lace lingers on wet sand, drains fast off dry ground
                map.foamLevel[x+y*w] -= map.foamLevel[x+y*w] * (map.wetMap[x+y*w] > 200 ? 0.5f : 3.f) * dTime;
            }
            if(0){
				// foamSpawnerHead++;
				// if(foamSpawnerHead > FOAMSPAWNER_MAX) foamSpawnerHead = 0;
				// foamSpawner[foamSpawnerHead].pos.x = x;
				// foamSpawner[foamSpawnerHead].pos.y = y;
				// foamSpawner[foamSpawnerHead].amount = velDiff;
            }

			// map.foamLevel[x+y*map.w] += 0.1f*(map.waterVel[x+y*map.w].x*map.waterVel[x+y*map.w].x+map.waterVel[x+y*map.w].y*map.waterVel[x+y*map.w].y);

            map.foamLevel[x+y*w]  = minf(map.foamLevel[x+y*w], 1000.f);
        	map.foamLevel[x+y*w] -= minf(map.foamLevel[x+y*w], 1.f * dTime);

//- map.lava[x+y*w].depth/10.f
			if(map.lava[x+y*w].depth > 0.f){
				float lavaConverted = minf(map.lava[x+y*w].depth, clampf(1.f / map.lava[x+y*w].depth, 0.25f, 0.5f)  * dTime);
				map.lava[x+y*w].depth -= lavaConverted; 
				map.stone[x+y*w] += lavaConverted * 0.5f;
				map.stone[x+y*w] += map.sand[x+y*w] * 0.75f;
				map.sand[x+y*w] = 0.f;

				// float r = sinf(window.time.ms10 / 100.f);
				// map.argbStone[x + y * map.w].r = pallete.stone.r + r*5.f;
				// map.argbStone[x + y * map.w].g = pallete.stone.g + r*5.f;
				// map.argbStone[x + y * map.w].b = pallete.stone.b + r*5.f;
				
				// if((map.lavaVel[x+y*w].x*map.lavaVel[x+y*w].x)+(map.lavaVel[x+y*w].y*map.lavaVel[x+y*w].y) < 1.f){
					if(rand() % 10000 < 1){
						map.lavaFoamLevel[x+y*w] +=  500.f * dTime;
					}

				// }
				map.lavaFoamLevel[x+y*w]  = minf(map.lavaFoamLevel[x+y*w], 1000.f);
				map.lavaFoamLevel[x+y*w] -= minf(map.lavaFoamLevel[x+y*w], 0.01f * dTime);

				if(map.water[x+y*w].depth > 0.f){
					lavaConverted = minf(minf(map.lava[x+y*w].depth, map.water[x+y*w].depth), 2.f * dTime);
					map.lava[x+y*w].depth  -= lavaConverted; 
					map.stone[x+y*w]       += lavaConverted;
					map.water[x+y*w].depth -= lavaConverted * 1.f; 
					map.water[x+y*w].down  -= lavaConverted * 1.f; 
					map.water[x+y*w].up    -= lavaConverted * 1.f; 
					map.water[x+y*w].left  -= lavaConverted * 1.f; 
					map.water[x+y*w].right -= lavaConverted * 1.f; 
					map.mist[x+y*w].depth  += lavaConverted * 4.f; 
					// map.mist[x+y*w].down   += lavaConverted * 5.f; 
					// map.mist[x+y*w].up     += lavaConverted * 5.f; 
					// map.mist[x+y*w].left   += lavaConverted * 5.f; 
					// map.mist[x+y*w].right  += lavaConverted * 5.f; 

				}
			}else{
				map.lavaFoamLevel[x+y*w] = 0;
			}

			map.mist[x+y*w].depth -= minf(map.mist[x+y*w].depth, 0.25f * dTime);

        }
    }


    for(int y=0;y<h;y++){
        for(int x=0;x<w;x++){
            map.height[x + y * w] = map.stone[x + y * w] + map.sand[x + y * w];
        }
    }


    simFluid(map.lava, map.height, 9.81f, 20.f, map.tileWidth, w, h, 1.f, minf(dTime*program.simSpeed, 0.13f));


	//Handle border conditions of fluids
	for (int y = 0; y < h; y++)
	{
		map.lava[2 + y * w].depth += map.lava[1 + y * w].depth;
		map.lava[1 + y * w].depth = 0.f;
		map.lava[1 + y * w].right += map.lava[2 + y * w].left;
		map.lava[2 + y * w].left = 0.f;
		map.lava[(w - 2) + y * w].depth += map.lava[(w - 1) + y * w].depth;
		map.lava[(w - 1) + y * w].depth = 0.f;
		map.lava[(w - 1) + y * w].left += map.lava[(w - 2) + y * w].right;
		map.lava[(w - 2) + y * w].right = 0.f;
		
	}
	for (int x = 0; x < w; x++)
	{
		map.lava[x + 2 * w].depth += map.lava[x + 1 * w].depth;
		map.lava[x + 1 * w].depth = 0.f;
		map.lava[x + 1 * w].up += map.lava[x + 2 * w].down;
		map.lava[x + 2 * w].down = 0;
		map.lava[x + (h - 2) * w].depth += map.lava[x + (h - 1) * w].depth;
		map.lava[x + (h - 1) * w].depth = 0.f;
		map.lava[x + (h - 1) * w].down += map.lava[x + (h - 2) * w].up;
		map.lava[x + (h - 2) * w].up = 0.f;
	}


	//Add lava to height
    for(int y=0;y<h;y++){
        for(int x=0;x<w;x++){
            map.height[x + y * w] += map.lava[x + y * w].depth;
        }
    }


	for(int i=0;i<1;i++){
		// simFluidSWE(&(map.waterSWE), map.height, 9.81f, 0.f, map.tileWidth, w, h, 0.90f, 0.01f /*minf(dTime*program.simSpeed, 0.13f)*/);

	}

	// Two half steps with less damping: waves travel further and pass through each other, and the smaller
	// step keeps deep water stable (the single big step needed heavy friction to avoid spikes)
	for (int k = 0; k < 2; k++)
		simFluid(map.water, map.height, 9.81f, 0.f, map.tileWidth, w, h, 0.995f, 0.5f * minf(dTime*program.simSpeed, 0.13f));

	// Bed friction: a thin sheet of water drags on the sand, so swash runs up and drains back slowly
	{
		float dt = minf(dTime*program.simSpeed, 0.13f);
		for (int i = 0; i < w * h; i++){
			float d = map.water[i].depth;
			if (d <= 0.f || d > 1.f) continue;
			float f = 1.f / (1.f + dt * 0.25f / (d + 0.03f));
			map.water[i].right *= f; map.water[i].left *= f; map.water[i].up *= f; map.water[i].down *= f;
		}
	}

	// Wave collisions. The pipe model is linear, so opposing waves would pass through each other.
	// Where flows meet head-on, they stop each other, the water heaps up into a peak (mass pulled
	// from the neighbours), and the peak throws off foam and spray. The peak then collapses and rings outward.
	{
		static float dd[MAPW * MAPH];
		memset(dd, 0, sizeof(dd));
		for (int y = 2; y < h - 2; y++){
			for (int x = 2; x < w - 2; x++){
				int i = x + y * w;
				if (map.water[i].depth < 0.1f) continue;
				fluid_t *L = &map.water[i - 1], *R = &map.water[i + 1], *U = &map.water[i - w], *D = &map.water[i + w];
				float c = minf(L->right, R->left) + minf(U->down, D->up); // head-on inflow
				if (c < 0.05f) continue;
				// inelastic: the opposing streams lose most of their momentum into the collision
				float keep = 1.f / (1.f + 2.f * c);
				L->right *= keep; R->left *= keep; U->down *= keep; D->up *= keep;
				// heap up: move water from the four neighbours into the collision tile
				float take = minf(c * 0.25f * dTime * 6.f, 0.5f);
				int nb[4] = {i - 1, i + 1, i - w, i + w};
				for (int n = 0; n < 4; n++){
					float t = minf(take, map.water[nb[n]].depth * 0.2f);
					dd[nb[n]] -= t; dd[i] += t;
				}
				if (map.foamLevel[i] < 8.f) map.foamLevel[i] += c * 6.f * dTime;
				map.mist[i].depth += c * 0.4f * dTime; // spray
			}
		}
		for (int i = 0; i < w * h; i++) map.water[i].depth += dd[i];
	}

	scenario.time += dTime;
	if (scenario.type == SCN_STREAM){
		// Spring where the channel starts, drain along the two front edges
		for (int y = -3; y <= 3; y++){
			for (int x = -3; x <= 3; x++){
				int sx = scenario.sourceX + x, sy = scenario.sourceY + y;
				if (x * x + y * y > 9 || sx < 3 || sy < 3) continue;
				map.water[sx + sy * w].depth += 9.f * dTime;
			}
		}
		for (int y = 3; y < h - 3; y++){
			for (int x = 3; x < w - 3; x++){
				if (x > w - 8 || y > h - 8) map.water[x + y * w].depth *= 0.9f; // water leaves the map
			}
		}
	} else if (scenario.type == SCN_BEACH){
		// Drive the sea at the two front edges: a swell plus a slower set, so waves vary
		float t = scenario.time;
		for (int y = 3; y < h - 3; y++){
			for (int x = 3; x < w - 3; x++){
				int edge = mini(w - 4 - x, h - 4 - y); // tiles from the front edges
				if (edge > 5) continue;
				// three swells at different periods and angles cross each other, and come in sets,
				// so crests vary in height, bend and break apart instead of marching in identical lines
				float u = (float)(x - y);
				float sets = 0.65f + 0.35f * sinf(t * 0.11f) + 0.2f * sinf(t * 0.047f + 2.f);
				float wave = sets * (1.3f * sinf(t * 0.95f + u * 0.015f)
				                   + 0.8f * sinf(t * 0.63f - u * 0.045f + 1.f)
				                   + 0.45f * sinf(t * 1.55f + u * 0.11f + 2.f))
				           + 0.5f * sinf(t * 0.37f + u * 0.03f + 1.3f);
				float target = scenario.seaLevel + wave;
				int i = x + y * w;
				float want = maxf(target - map.height[i], 0.f);
				map.water[i].depth += (want - map.water[i].depth) * 0.25f;
			}
		}
	}

	// Damp grid-sized ripples (a known artifact of this fluid model) by exchanging a little water
	// between wet neighbours toward a level surface. Mass is conserved; long waves are barely touched.
	{
		static float dd[MAPW * MAPH];
		memset(dd, 0, sizeof(dd));
		const float k = 0.06f;
		for (int y = 2; y < h - 2; y++){
			for (int x = 2; x < w - 2; x++){
				int i = x + y * w;
				float di = map.water[i].depth;
				if (di < 0.05f) continue;
				float si = map.height[i] + di;
				int nb[2] = {i + 1, i + w};
				for (int q = 0; q < 2; q++){
					int j = nb[q];
					float dj = map.water[j].depth;
					if (dj < 0.05f) continue;
					float ex = k * (si - (map.height[j] + dj)) * 0.5f;
					ex = clampf(ex, -0.2f * dj, 0.2f * di);
					dd[i] -= ex; dd[j] += ex;
				}
			}
		}
		for (int i = 0; i < w * h; i++) map.water[i].depth = maxf(map.water[i].depth + dd[i], 0.f);

		// Biharmonic (4th-order) filter on the surface: damps short wavelengths ~16x harder than the
		// plain smoothing above, so the trains of tiny trailing ripples behind big waves die out while
		// the big waves themselves keep going. Flux form, so water is conserved.
		static float lap[MAPW * MAPH];
		for (int y = 2; y < h - 2; y++){
			for (int x = 2; x < w - 2; x++){
				int i = x + y * w;
				if (map.water[i].depth < 0.05f) { lap[i] = 0.f; continue; }
				float si = map.height[i] + map.water[i].depth, sum = 0.f; int n = 0;
				int nb[4] = {i + 1, i - 1, i + w, i - w};
				for (int q = 0; q < 4; q++){ int j = nb[q]; if (map.water[j].depth < 0.05f) continue; sum += map.height[j] + map.water[j].depth - si; n++; }
				lap[i] = sum; // only between wet tiles, so shorelines aren't pulled on
			}
		}
		memset(dd, 0, sizeof(dd));
		const float kb = 0.015f; // explicit 4th-order filter is stable below ~0.03
		for (int y = 2; y < h - 2; y++){
			for (int x = 2; x < w - 2; x++){
				int i = x + y * w;
				float di = map.water[i].depth;
				if (di < 0.05f) continue;
				int nb[2] = {i + 1, i + w};
				for (int q = 0; q < 2; q++){
					int j = nb[q];
					float dj = map.water[j].depth;
					if (dj < 0.05f) continue;
					float ex = kb * (lap[j] - lap[i]); // i -> j
					ex = clampf(ex, -0.1f * dj, 0.1f * di);
					dd[i] -= ex; dd[j] += ex;
				}
			}
		}
		for (int i = 0; i < w * h; i++) map.water[i].depth = maxf(map.water[i].depth + dd[i], 0.f);
	}


	// memcpy(map.water.depth, map.waterSWE.depth, sizeof(float)*map.w*map.h);

	//Handle border conditions of fluids
	for (int y = 0; y < h; y++)
	{
		map.water[3 + y * w].depth += map.water[2 + y * w].depth;
		map.water[2 + y * w].depth = 0.f;
		map.water[2 + y * w].right += map.water[3 + y * w].left;
		map.water[3 + y * w].left = 0.f;
		map.water[(w - 3) + y * w].depth += map.water[(w - 2) + y * w].depth;
		map.water[(w - 2) + y * w].depth = 0.f;
		map.water[(w - 2) + y * w].left += map.water[(w - 3) + y * w].right;
		map.water[(w - 3) + y * w].right = 0.f;
		
	}
	for (int x = 0; x < w; x++)
	{
		map.water[x + 3 * w].depth += map.water[x + 2 * w].depth;
		map.water[x + 2 * w].depth = 0.f;
		map.water[x + 2 * w].up += map.water[x + 3 * w].down;
		map.water[x + 3 * w].down = 0;
		map.water[x + (h - 3) * w].depth += map.water[x + (h - 2) * w].depth;
		map.water[x + (h - 2) * w].depth = 0.f;
		map.water[x + (h - 2) * w].down += map.water[x + (h - 3) * w].up;
		map.water[x + (h - 3) * w].up = 0.f;
	}


    //Add water to height
    for(int y=0;y<h;y++){
        for(int x=0;x<w;x++){
            map.height[x + y * w] += map.water[x + y * w].depth;
        }
    }


    simFluid(map.mist, map.height, 9.81f, 1.f, map.tileWidth, w, h, 0.20f, minf(dTime*program.simSpeed, 0.13f));

	//Add mist to height
	for(int y=0;y<h;y++){
		for(int x=0;x<w;x++){
			map.height[x + y * w] += map.mist[x + y * w].depth;
		}
	}


	//Handle border conditions of fluids
	for (int y = 0; y < h; y++)
	{
		map.mist[4 + y * w].depth += map.mist[3 + y * w].depth;
		map.mist[3 + y * w].depth = 0.f;
		map.mist[3 + y * w].right += map.mist[4 + y * w].left;
		map.mist[4 + y * w].left = 0.f;
		map.mist[(w - 4) + y * w].depth += map.mist[(w - 3) + y * w].depth;
		map.mist[(w - 3) + y * w].depth = 0.f;
		map.mist[(w - 3) + y * w].left += map.mist[(w - 4) + y * w].right;
		map.mist[(w - 4) + y * w].right = 0.f;
		
	}
	for (int x = 0; x < w; x++)
	{
		map.mist[x + 4 * w].depth += map.mist[x + 3 * w].depth;
		map.mist[x + 3 * w].depth = 0.f;
		map.mist[x + 3 * w].up += map.mist[x + 4 * w].down;
		map.mist[x + 4 * w].down = 0;
		map.mist[x + (h - 4) * w].depth += map.mist[x + (h - 3) * w].depth;
		map.mist[x + (h - 3) * w].depth = 0.f;
		map.mist[x + (h - 3) * w].down += map.mist[x + (h - 4) * w].up;
		map.mist[x + (h - 4) * w].up = 0.f;
	}

    static int wetCounter = 0;
    int dryTick = (++wetCounter & 7) == 0;
#ifdef SPEED_STATS
    float vmax = 0.f, vsum = 0.f; int vn = 0;
#endif
    for(int y=1;y<h-1;y++){
        for(int x=1;x<w-1;x++){
            // calculate velocity
            map.waterVel[x + y * w].x = (map.water[(x - 1) + (y)*w].right - map.water[(x) + (y)*w].left + map.water[(x) + (y)*w].right - map.water[(x + 1) + (y)*w].left); // X
            map.waterVel[x + y * w].y = (map.water[(x) + (y - 1)*w].down - map.water[(x) + (y)*w].up + map.water[(x) + (y)*w].down - map.water[(x) + (y + 1)*w].up);       // Y

			map.lavaVel[x + y * w].x = (map.lava[(x - 1) + (y)*w].right - map.lava[(x) + (y)*w].left + map.lava[(x) + (y)*w].right - map.lava[(x + 1) + (y)*w].left) / (32.f); // X
            map.lavaVel[x + y * w].y = (map.lava[(x) + (y - 1)*w].down - map.lava[(x) + (y)*w].up + map.lava[(x) + (y)*w].down - map.lava[(x) + (y + 1)*w].up) / (32.f);       // Y

            map.present[x + y * w].water = (map.water[x + y * w].depth > 0.01f) ? 1 : 0;
#ifdef SPEED_STATS
            if (map.present[x + y * w].water) { float sp = sqrtf(map.waterVel[x+y*w].x*map.waterVel[x+y*w].x + map.waterVel[x+y*w].y*map.waterVel[x+y*w].y); vmax = maxf(vmax, sp); vsum += sp; vn++; }
#endif
            if (map.present[x + y * w].water){
                map.wetMap[x + y * w] = 255;
                // impact: water that is stopped suddenly (by other water, a bank or a wall) bursts into foam and spray
                static float prevSpeed[MAPW * MAPH];
                int i = x + y * w;
                float sp = sqrtf(map.waterVel[i].x * map.waterVel[i].x + map.waterVel[i].y * map.waterVel[i].y);
                float hit = (prevSpeed[i] - sp) / dTime - 40.f; // deceleration beyond normal sloshing
                prevSpeed[i] = sp;
                if (hit > 0.f && map.water[i].depth > 0.05f){
                    hit = minf(hit, 400.f);
                    if (map.foamLevel[i] < 8.f) map.foamLevel[i] += hit * 0.004f;
                    map.mist[i].depth += hit * 0.0012f;
                }
            }
            else {
                if (map.wetMap[x + y * w] && dryTick) map.wetMap[x + y * w]--; // dries in ~35 s
                // capillary wicking: sand next to wet ground gets damp, giving a soft dark margin around water
                if (dryTick && map.sand[x + y * w] > 0.f){
                    int nw = maxi(maxi(map.wetMap[x - 1 + y * w], map.wetMap[x + 1 + y * w]), maxi(map.wetMap[x + (y - 1) * w], map.wetMap[x + (y + 1) * w])) - 45;
                    if (nw > map.wetMap[x + y * w]) map.wetMap[x + y * w] = (uint8_t)nw;
                }
            }
            map.present[x + y * w].mist  = (map.mist[x + y * w].depth > 0.01f) ? 1 : 0;
            map.present[x + y * w].lava  = (map.lava[x + y * w].depth > 0.01f) ? 1 : 0;
        }
    }


    
#ifdef SPEED_STATS
    static int statC = 0; if ((++statC % 60) == 0 && vn) printf("water tiles %d speed avg %.2f max %.2f foam@max\n", vn, vsum / vn, vmax);
#endif
    erodeAndDeposit(map.sand, map.susSed, map.stone, map.water, map.waterVel, w, h); // flowing water carries sand
    relax(map.sand, map.stone, 45.f, 9.81f, w, h, minf(dTime*program.simSpeed, 0.13f)); 
    // Under water, waves and currents keep shuffling the bed: sand slides toward lower neighbours, faster
    // where the water moves, so pits fill and sharp ridges round off. Mass conserving.
    {
        static float ds[MAPW * MAPH];
        memset(ds, 0, sizeof(ds));
        for (int y = 3; y < h - 3; y++){
            for (int x = 3; x < w - 3; x++){
                int i = x + y * w;
                if (map.water[i].depth < 0.05f || map.sand[i] <= 0.f) continue;
                float sp = sqrtf(map.waterVel[i].x * map.waterVel[i].x + map.waterVel[i].y * map.waterVel[i].y);
                float k = minf((0.02f + 0.01f * sp) * dTime, 0.05f);
                float hi = map.stone[i] + map.sand[i];
                int nb[4] = {i + 1, i - 1, i + w, i - w};
                for (int q = 0; q < 4; q++){
                    int j = nb[q];
                    float diff = hi - (map.stone[j] + map.sand[j]);
                    if (diff <= 0.f) continue;
                    float mv = minf(k * diff, map.sand[i] * 0.2f);
                    ds[i] -= mv; ds[j] += mv;
                }
            }
        }
        for (int i = 0; i < w * h; i++) map.sand[i] = maxf(map.sand[i] + ds[i], 0.f);
    }
    advect(map.susSed, map.susSed2, map.waterVel, w, h, minf(dTime*program.simSpeed, 0.13f));

    //Advect the foam
    advect(map.foamLevel, map.foamLevelBuffer, map.waterVel, w, h, minf(dTime*program.simSpeed, 0.13f));
    advect(map.lavaFoamLevel, map.lavaFoamLevelBuffer, map.lavaVel, w, h, minf(dTime*program.simSpeed, 0.13f));



}


static void init()
{

	map.w = MAPW;
	map.h = MAPH;
	map.tileWidth = 1.f;

	// map.waterSWE.depth = calloc(map.w * map.h, sizeof(float));
	// map.waterSWE.flow = calloc(map.w * map.h, sizeof(vec2f_t));

	renderMapBuffer.height = calloc(map.w * map.h, sizeof(float));
	renderMapBuffer.mistDepth = calloc(map.w * map.h, sizeof(float));
	renderMapBuffer.argb = calloc(map.w * map.h, sizeof(argb_t));
	renderMapBuffer.argbBlured = calloc(map.w * map.h, sizeof(argb_t));

	map.sunAngle = M_PI / 6.f;

	g_cam.zoom = minf((float)map.w / (float)rendererSizeX, (float)map.h / (float)rendererSizeY);
	
	//Center camera to map
	vec2f_t screenCenter = {rendererSizeX / 2, rendererSizeY / 2 + 50};
	for(int i=0;i<10;i++){
		vec2f_t worldCenter = world2screen(map.w / 2, map.h / 2, g_cam);
		vec2f_t centerDiff = {worldCenter.x - screenCenter.x, worldCenter.y - screenCenter.y};
		cam_pan(&g_cam, centerDiff.x, centerDiff.y);
	}
	//Rotate camera so shadows start from right to left
	cam_rot(&g_cam, 0.f);

	//Init tool values
	cursor.amount = 10;
	cursor.radius = 15;
	cursor.tool = TOOL_WATER;


	//Call javascript that synchronise initialized settings with html gui
	switch (cursor.tool)
	{
	case TOOL_WATER:
		EM_ASM(Water.checked = true;);
		break;
	case TOOL_SAND:
		EM_ASM(Sand.checked = true;);
		break;	
	case TOOL_STONE:
		EM_ASM(Stone.checked = true;);
		break;
	default:
		break;
	}
	//set html sliders
	EM_ASM_({
		toolAmountAmount.value = $0;
		toolAmountSlider.value = $0;
		toolRadiusAmount.value = $1;
		toolRadiusSlider.value = $1;
    }, cursor.amount, cursor.radius);


	scenario.type = SCN_NONE; generateTerrain(terrainGen.maxHeight, terrainGen.detail, terrainGen.sand, terrainGen.x, terrainGen.y, map.w, map.h, &map);


	map.flags.updateShadowMap = 1; // make sure shadows are updated after map load
	map.flags.updateColorMap = 1;  // make sure shadows are updated after map load



	// Generate initial stone rgb map
	
	for (int y = 0; y < map.h; y++)
	{
		for (int x = 0; x < map.w; x++)
		{//     octaves    =   6     -- number of "octaves" of noise3() to sum
//     lacunarity = ~ 2.0   -- spacing between successive octaves (use exactly 2.0 for wrapping output)
//     gain       =   0.5   -- relative weighting applied to each successive octave
//     offset     =   1.0?  -- used to invert the ridges, may need to be larger, not sure
//
			map.argbStone[x + y * map.w] = pallete.stone;
			float r = stb_perlin_turbulence_noise3((float)x / (float)map.w, (float)y / (float)map.h,0.f, 20.0f, 0.5f, 4, 0, 0, 0);
			map.argbStone[x + y * map.w].r += (0.5f + r/2.f)*28.f - 28;
			map.argbStone[x + y * map.w].g += (0.5f + r/2.f)*28.f - 28;
			map.argbStone[x + y * map.w].b += (0.5f + r/2.f)*28.f - 28;


			#ifdef GENERATE_CHECKERBOARD
			int tileSize = 32; // adjust tileSize for larger/smaller checkers
			int check = ((x / tileSize) + (y / tileSize)) % 2;
			if (check == 0) {
				map.argbStone[x + y * map.w].r = 200;
				map.argbStone[x + y * map.w].g = 50;
				map.argbStone[x + y * map.w].b = 50;
			} else {
				map.argbStone[x + y * map.w].r = 50;
				map.argbStone[x + y * map.w].g = 200;
				map.argbStone[x + y * map.w].b = 200;
			}
			#endif

		}
	}


	// generate initial sand rgb map
	for (int y = 0; y < map.h; y++)
	{
		for (int x = 0; x < map.w; x++)
		{
			map.argbSed[x + y * map.w].r = pallete.sand.r + (-4 + rand() % 8);
			map.argbSed[x + y * map.w].g = pallete.sand.g;
			map.argbSed[x + y * map.w].b = pallete.sand.b + (-4 + rand() % 8);
			// if(x > 100 && x < 150 && y > 100 && y < 150){
			// 	map.argbSed[x + y * map.w].r = 50;
			// }
		}
	}

	for(int y=0;y<map.h;y++){
        for(int x=0;x<map.w;x++){
            map.height[x + y * map.w] = map.stone[x + y * map.w] + map.sand[x + y * map.w];
        }
    }

	// for(int y=0;y<map.h;y++){
    //     for(int x=0;x<map.w;x++){
    //         map.sand[x + y * map.w] = 0.f;
	// 		map.stone[x + y * map.w] = 0.f;
	// 		map.water[x + y * map.w].depth = 0.f;
    //     }
    // }

	// Generate a stone tower in the middle
	for(int y = map.h/2 - 10; y < map.h/2 + 10; y++){
		for(int x = map.w/2 - 10; x < map.w/2 + 10; x++){
			// map.stone[x + y * map.w] = 100.f;
		}
	}

#ifndef __EMSCRIPTEN__
	if (getenv("SANDBOX_MAP") && !strcmp(getenv("SANDBOX_MAP"), "stream")) generateStreamMap();
	if (getenv("SANDBOX_MAP") && !strcmp(getenv("SANDBOX_MAP"), "beach")) generateBeachMap();
	if (getenv("SANDBOX_TIME")) timeOfDay = atof(getenv("SANDBOX_TIME")); // native test hook
	if (getenv("SANDBOX_DAYSPEED")) daySpeed = atof(getenv("SANDBOX_DAYSPEED"));
#endif
	updateSun();
	drawBackground(backgroundLayer);


	// Init droplets to random positions within a 3d box
	for(int i = 0; i < droplets.max; i++){
		droplets.active[i] = 1;
		droplets.array[i].pos.x = rand() % map.w;
		droplets.array[i].pos.y = rand() % map.h;
		droplets.array[i].pos.z = rand() % 100;
		droplets.array[i].vel.x = 0.f;//rand() % 10 - 10.f;
		droplets.array[i].vel.y = 0.f;//rand() % 10 - 10.f;
		droplets.array[i].vel.z = 0.f;//rand() % 10 - 10.f;
	}

}



#ifdef PERF_STATS
static double perfSim, perfLight, perfColor;
#endif
void process(){
	


	// Fixed sim steps so water moves at the same speed whatever the frame rate.
	// The old variable step (dTime*simSpeed capped at 0.13) ran slower on slow devices.
	static float simAccumulator = 0.f;
	const float simStep = 1.f / 60.f; // seconds of real time per step
	simAccumulator = minf(simAccumulator + window.time.dTime, simStep * 3.f); // at most 3 steps per frame
	while (simAccumulator >= simStep)
	{
#ifdef PERF_STATS
		double ts = getWindowTime(); simulation(simStep); perfSim += getWindowTime() - ts;
#else
		PROFILE(simulation(simStep);)
#endif
		simAccumulator -= simStep;
	}

	timeOfDay = fmodf(timeOfDay + daySpeed * window.time.dTime, 24.f);
	updateSun();
	if (window.time.tick.ms100 || map.flags.updateShadowMap == true)
	{
#ifdef PERF_STATS
		double ts = getWindowTime(); generateShadowMap(); perfLight += getWindowTime() - ts;
#else
		PROFILE(generateShadowMap();)
#endif
	}
	static float skyTimer = 0.f;
	skyTimer += window.time.dTime;
	if (skyTimer > 1.f)
	{
		skyTimer = 0.f;
		drawBackground(backgroundLayer); // sky behind mist follows the time of day
		EM_ASM_({ if (typeof timeOfDaySlider !== 'undefined' && document.activeElement !== timeOfDaySlider) { timeOfDaySlider.value = $0; if (typeof timeOfDayText === 'function') timeOfDayAmount.value = timeOfDayText($0); } }, timeOfDay);
	}

	if (window.time.tick.ms10 || map.flags.updateColorMap == true)
	{
#ifdef PERF_STATS
		double ts = getWindowTime(); generateColorMap(); perfColor += getWindowTime() - ts;
#else
		PROFILE(generateColorMap();)
#endif
	}


}


void renderDroplets(Layer layer, Droplets* droplets, camera_t cam)
{
	clearLayer(layer);

	for(int i = 0; i < droplets->max; i++){
		if(droplets->active[i]){
			Droplet droplet = droplets->array[i];
			vec2f_t sPos = world2screen3D(droplet.pos.x,droplet.pos.y, droplet.pos.z, cam);
			if(sPos.x >= layer.w || sPos.x < 0 || sPos.y >= layer.h || sPos.y < 0){
				continue;
			}
			argb_t color = (argb_t){255, 255, 255, 50};
			// drawPoint(layer, sPos.x, sPos.y, color);
			layer.frameBuffer[(int)sPos.x + (int)sPos.y * layer.w].r = color.r ;//clampi(layer.frameBuffer[(int)sPos.x + (int)sPos.y * layer.w].r + color.r, 0, 255);
			layer.frameBuffer[(int)sPos.x + (int)sPos.y * layer.w].g = color.g ;//clampi(layer.frameBuffer[(int)sPos.x + (int)sPos.y * layer.w].g + color.g, 0, 255);
			layer.frameBuffer[(int)sPos.x + (int)sPos.y * layer.w].b = color.b ;//clampi(layer.frameBuffer[(int)sPos.x + (int)sPos.y * layer.w].b + color.b, 0, 255);
			layer.frameBuffer[(int)sPos.x + (int)sPos.y * layer.w].a = clampi(layer.frameBuffer[(int)sPos.x + (int)sPos.y * layer.w].a + color.a, 0, 255);

		}
	}
}

void updateDroplets(Droplets* droplets, float dTime)
{
	for(int i = 0; i < droplets->max; i++){
		if(droplets->active[i]){
			Droplet* droplet = &droplets->array[i];
			
			// Update droplet velocities
			droplet->vel.z -= 9.81f * dTime;

			// Update droplet positions
			droplet->pos.x += droplet->vel.x * dTime;
			droplet->pos.y += droplet->vel.y * dTime;
			droplet->pos.z += droplet->vel.z * dTime;
			
			// Handle collosion with the ground and edges
			if(droplet->pos.z < map.height[(int)droplet->pos.x + (int)droplet->pos.y * map.w]){
				// Reset droplet position
				droplet->pos.z = map.height[(int)droplet->pos.x + (int)droplet->pos.y * map.w];
				droplet->vel.z = -droplet->vel.z * 0.5f;

				// Apply gradient to droplet velocity
				vec2f_t gradient;
				gradient.x = map.height[(int)droplet->pos.x - 1 + (int)droplet->pos.y * map.w] - map.height[(int)droplet->pos.x + 1 + (int)droplet->pos.y * map.w];
				gradient.y = map.height[(int)droplet->pos.x + ((int)droplet->pos.y - 1) * map.w] - map.height[(int)droplet->pos.x + ((int)droplet->pos.y + 1) * map.w];
				droplet->vel.x += gradient.x * 0.9f;
				droplet->vel.y += gradient.y * 0.9f;
			}

			droplet->vel.x *= 0.999f;
			droplet->vel.y *= 0.999f;
			droplet->vel.z *= 0.999f;

			if(droplet->pos.x < 0)
			{
				droplet->pos.x = 0;
				droplet->vel.x = -droplet->vel.x;
			}
			if(droplet->pos.x > map.w)
			{
				droplet->pos.x = map.w;
				droplet->vel.x = -droplet->vel.x;
			}
			if(droplet->pos.y < 0)
			{
				droplet->pos.y = 0;
				droplet->vel.y = -droplet->vel.y;
			}
			if(droplet->pos.y > map.h)
			{
				droplet->pos.y = map.h;
				droplet->vel.y = -droplet->vel.y;
			}
		}
	}
}


static int mainLoop()
{


#ifdef DEBUG
	char titleString[200];
	sprintf(titleString, "fps: %.2f, ms: %.2f", window.time.fps, 1000.f*window.time.dTime);
	if(window.time.tick.ms100) window_setTitle(titleString);
#endif /*DEBUG*/

	

	PROFILE(updateInput();)



	PROFILE(process();)

	//Update buffers that render will use
	renderMapBuffer.mapW = map.w;
	renderMapBuffer.mapH = map.h;
	for(int i = 0; i < MAPW * MAPH; i++)
	{
		renderMapBuffer.height[i] = map.height[i];
		renderMapBuffer.mistDepth[i] = map.mist[i].depth;
		renderMapBuffer.argb[i] = map.argb[i];
		renderMapBuffer.argbBlured[i] = map.argbBlured[i];
	}

#ifdef PERF_STATS
	static double tSim, tLight, tColor, tRender, tFrames; static double tPrev = 0;
	double t0 = getWindowTime();
#endif
	PROFILE(render(botLayer, &renderMapBuffer);)
#ifdef PERF_STATS
	tRender += getWindowTime() - t0; tFrames++; tSim = perfSim; tLight = perfLight; tColor = perfColor;
	if (tFrames >= 120){ printf("ms/frame: sim %.2f light %.2f color %.2f render %.2f | frame %.2f\n", 1000*tSim/tFrames, 1000*tLight/tFrames, 1000*tColor/tFrames, 1000*tRender/tFrames, 1000*(getWindowTime()-tPrev)/tFrames); tSim = tLight = tColor = tRender = tFrames = 0; perfSim = perfLight = perfColor = 0; tPrev = getWindowTime(); }
#endif

	
	// Render middle layer
	// Render droplets

	drawUI(uiLayer);

#ifdef DEBUG
	drawProfile(uiLayer,10,10);
#endif

	return window_run();
}



int main()
{
	// Disable console buffering
	setbuf(stdout, NULL);
	setbuf(stderr, NULL);
	#ifdef _WIN32
		// Windows-specific code to enable UTF-8
		system("CHCP 65001"); // Enable unicode characters in the terminal
	#endif

	//Print title and set window title
	sprintf(window.title, "%s %d.%d.%d - %s %s\n", APP_NAME, APP_VER_MAJOR, APP_VER_MINOR, APP_VER_BUILD, __DATE__, __TIME__);
	printf("%s", window.title);


	window.drawSize.w = rendererSizeX;
	window.drawSize.h = rendererSizeY;
	window.size.w = windowSizeX;
	window.size.h = windowSizeY;

	window.settings.vSync = false;
	


	window_init();

	backgroundLayer = window_createLayer();
	// init bottom layer
	botLayer = window_createLayer();
	// init middle layer
	midLayer = window_createLayer();
	// init top layer
	uiLayer = window_createLayer();
	

	
	

	PROFILE(init();)


	//Create two seperate running threads, one will update the simulation and one will render the map
	// pthread_t render_pthread;
	// pthread_t process_pthread;
	
	// if(pthread_create(&render_pthread, NULL, renderThread, NULL)) printf("Error creating thread\n");
	// if(pthread_create(&process_pthread, NULL, processThread, NULL)) printf("Error creating thread\n");

#ifdef __EMSCRIPTEN__
	emscripten_set_main_loop((void (*)(void))mainLoop, 0, 1);
#else
	while (mainLoop())
	{
	}
#endif

#ifdef DEBUG
	css_profile.print();
#endif /*DEBUG*/



	return 0;
}



