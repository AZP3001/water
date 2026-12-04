/**
 * @file terrainGeneration.c
 * @brief Terrain generation implementation using Perlin noise
 * 
 * This file contains the implementation of terrain generation algorithms
 * using Perlin noise from the stb library to create realistic heightmaps
 * with features like stone terrain and sand dunes.
 */

#define STB_PERLIN_IMPLEMENTATION
#include <stdlib.h> //rand()
#include "stb_perlin.h"
#include "window.h"
#include "globals.h"

#include "css_profile.h"

/**
 * @brief Generates terrain heightmap with stone and sand layers
 * 
 * @param maxHeight Maximum height of the terrain in meters
 * @param detail Level of detail/complexity for the terrain (affects number of octaves)
 * @param sand Sand level height as a percentage (0.0 - 1.0) of maxHeight
 * @param xOffset X-axis offset for the Perlin noise
 * @param yOffset Y-axis offset for the Perlin noise
 * @param mapW Width of the terrain map in pixels
 * @param mapH Height of the terrain map in pixels
 * @param map->stone Output array for the stone heightmap values
 * @param map->sand Output array for the sand layer heightmap values
 * 
 * @details
 * The function generates two heightmaps:
 * - A stone base terrain using layered Perlin noise
 * - A sand layer that forms dunes using ridge noise
 * 
 * The detail parameter controls the number of octaves used in the Perlin noise,
 * with more octaves creating more complex terrain features.
 */
void generateTerrain(float maxHeight, float detail, float sand, float xOffset, float yOffset, int mapW, int mapH, Map* map)
{
	
	int w = mapW;
	int h = mapH;
	
	// Zero current map
	for(int i = 0; i < w * h; i++)
	{
		fluid_t empty = {0};
		map->stone[i] = 0.f;
		map->sand[i] = 0.f;
		map->water[i] = empty;
		map->lava[i] = empty;
		map->mist[i] = empty;
	}

	float min = 0.f;
	float max = 0.f;
	float min2 = 0.f;
	float max2 = 0.f;
	int noOctaves = detail * 9.f;
	if(noOctaves == 0){
		for (int y = 0; y < h; y++)
		{
			for (int x = 0; x < w; x++)
			{
				map->stone[x + y * w] = 10.f;
				map->sand[x + y * w] = 0.f;

				min = 0.f;
				max = 100.f;
			}
		}
	}else{
		for (int y = 0; y < h; y++)
		{
			for (int x = 0; x < w; x++)
			{
				map->stone[x + y * w] = 0.f;
				map->sand[x + y * w] = 0.f;
				float oPow2 = 1.f;
				for(int o = 1; o <= noOctaves; o++, oPow2 *= 2.f){ 
					
					map->stone[x + y * w] += -fabsf(stb_perlin_noise3(oPow2*((float)x + xOffset)/(float)w, oPow2*((float)y + yOffset)/(float)h, 0, 0, 0, 0) / (oPow2));
					
				}
				

				min = minf(map->stone[x + y * w], min);
				max = maxf(map->stone[x + y * w], max);
			}
			// printf("\rGenerating terrain %f", (float)y / (float)h);
			// fflush(stdout);
		}
	}

	float sandHeight = clampf(sand, 0.f, 1.f) * maxHeight;

	float hDiff = max - min;
	for (int y = 0; y < h; y++)
	{
		for (int x = 0; x < w; x++)
		{
			//Normalize terrain height and multiply by max Height
			map->stone[x + y * w] = (-min + (map->stone[x + y * w])) / hDiff * maxHeight;

			//Flatten the stone to a height of 10m below sand height, then add 10m of sand on top along with dunes.
			if(map->stone[x + y * w] < sandHeight){
				if(map->stone[x + y * w] < sandHeight - 10.f){
					map->stone[x + y * w] = lerp(map->stone[x + y * w], (sandHeight - 10.f), (1.f - map->stone[x + y * w]/maxHeight));
				}
				
				// map->sand[x + y * w] = lerp(map->stone[x + y * w], sandHeight, (1.f - map->stone[x + y * w]/maxHeight)) - map->stone[x + y * w];
			}


			min2 = minf(map->stone[x + y * w], min2);
			max2 = maxf(map->stone[x + y * w], max2);
		}
	}

	for (int y = 2; y < h-2; y++)
	{
		for (int x = 2; x < w-2; x++)
		{
			if(map->stone[x + y * w] < sandHeight){
				map->sand[x + y * w] = (-min + stb_perlin_ridge_noise3(((float)x + xOffset)/(float)w, ((float)y + yOffset)/(float)h, 0.f, 2.5f, 2.8f, 1.f, 3, 0, 0, 0))  * 10.f * (1.f - map->stone[x + y * w] / sandHeight);
			}
		}

	}

	// for (int y = 0; y < h; y++)
	// {
	// 	for (int x = 0; x < w; x++)
	// 	{
	// 		vec2f_t prim = {
	// 			.x = map->stone[(x+1)+(y)*w] - map->stone[(x-1)+(y)*w],
	// 			.y = map->stone[(x)+(y+1)*w] - map->stone[(x)+(y-1)*w]
	// 			};
	// 		vec2f_t bis = {
	// 			.x = (map->stone[(x+1)+(y)*w] - map->stone[(x)+(y)*w]) - (map->stone[(x)+(y)*w] - map->stone[(x-1)+(y)*w]),
	// 			.y = (map->stone[(x)+(y+1)*w] - map->stone[(x)+(y)*w]) - (map->stone[(x)+(y)*w] - map->stone[(x)+(y-1)*w])
	// 		};


			
	// 		// map.argbStone[(x)+(y)*w].r += bis.x*10.f;
	// 		// map.argbStone[(x)+(y)*w].g += bis.y*10.f;
	// 		// map.argbStone[(x)+(y)*w].b += bis.y*10.f;
	// 		// map.argbStone[(x)+(y)*w].g = 0.f;
	// 		// map.argbStone[(x)+(y)*w].b = 0.f;
	// 	}
	// }




	printf("\nMapelevation extremes: %f -> %f\n" ,min2, max2);

}

#define RADIUS 3
const int radius = RADIUS;
const int diameter = 2 * (int)radius + 1;
const float sigma = radius / 4.f; // Width of distribution
const float s = 2.f * sigma * sigma; //Standard deviation I think
float gaussianWeights[(RADIUS * 2 + 1) * (RADIUS * 2 + 1)] = {0.f};


/**
 * @brief Simulates hydraulic erosion on a terrain using a particle-based approach
 * 
 * @param w Width of the terrain map
 * @param h Height of the terrain map
 * @param stone Pointer to the base terrain height map array
 * @param sand Pointer to the sand layer height map array
 * 
 * @details
 * This function simulates water droplets falling on the terrain and causing erosion.
 * Each droplet:
 * 1. Picks up sediment based on its velocity and the terrain slope
 * 2. Moves according to the terrain gradient and its inertia
 * 3. Deposits sediment when slowing down or moving uphill
 * 
 * Key parameters that control the erosion:
 * - Pcapacity: Maximum sediment a droplet can carry
 * - Pdeposition: Rate at which surplus sediment is deposited
 * - Perosion: Rate at which droplets erode the terrain
 * - Pevaporation: Rate at which droplets lose water
 * - initialSpeed: Starting velocity of droplets
 * - initialWaterVolume: Starting water volume of droplets
 * - inertia: How much droplets resist changing direction
 * - numberOfDroplets: Total number of droplets to simulate
 * 
 * The erosion uses a Gaussian kernel to distribute sediment pickup across a small area,
 * creating more natural-looking erosion patterns.
 */
void erode(int w, int h, float* stone, float* sand)
{
	
	float Pminslope = 0.f;
	float Pmaxslope = 1.f;
	float Pcapacity = 2.f;
	float Pdeposition = 0.1f; // how much of surplus sediment is deposited
	float Perosion = 0.01f;	 // how much a droplet can erode a tile
	float Pgravity = 9.81f;
	int Pmaxsteps = 100; // max number of steps for a droplet
	float Pevaporation = 0.03f;
	float initialSpeed = 1.f;
	float initialWaterVolume = 10.f;
	float inertia = 0.5f;
	int numberOfDroplets = 100;


	if(gaussianWeights[0] == 0.f)
	{
		// Fill the Gaussian weight table
		for (int j = -radius; j <= radius; j++)
		{
			for (int k = -radius; k <= radius; k++) 
			{
				int index = (j + (int)radius) * diameter + (k + (int)radius);
				gaussianWeights[index] = expf(-(k * k + j * j) / s) / (M_PI * s);
			}
		}
	}

	for (int iter = 0; iter < numberOfDroplets; iter++)
	{
		float dirX_new = 0;
		float dirY_new = 0;
		float dirX_old = 0;
		float dirY_old = 0;
		float x = 0;
		float y = 0;
		float hdiff = 0;
		float water = initialWaterVolume;
		float speed = initialSpeed;
		float sediment = 0;
		float capacity = 0;
		int earlyTerminationCount = 0;
		// get random starting coordinates
		x = rand() % w;
		y = rand() % h;


		int step = 0;
		for (step = 0; step < Pmaxsteps; step++)
		{

			int oldPosID = (int)(x) + (int)(y) * w;
			int oldX = (int)(x);
			int oldY = (int)(y);

			// Early termination conditions:
			// 1. If water volume is too small to cause changes
			// 2. If speed is too low for meaningful movement
			// 3. If the droplet is stationary (no direction)
			if (capacity < 0.1f && sediment < 0.1f) 
			{
				earlyTerminationCount++;
				if(earlyTerminationCount > 1)
				{
					// printf("Terminating early at step %d\n", step);
					break;
				}
			}
			else
			{
				earlyTerminationCount = 0;
			}

			// get slope gradient
			float slopeX = stone[(oldX + 1) + (oldY) * w] + sand[(oldX + 1) + (oldY) * w] - stone[(oldX - 1) + (oldY) * w] - sand[(oldX - 1) + (oldY) * w]; // height difference
			float slopeY = stone[(oldX) + (oldY + 1) * w] + sand[(oldX) + (oldY + 1) * w] - stone[(oldX) + (oldY - 1) * w] - sand[(oldX) + (oldY - 1) * w]; // height difference
			// get new direction
			dirX_new = dirX_new * inertia - slopeX * (1 - inertia);
			dirY_new = dirY_new * inertia - slopeY * (1 - inertia);

			// normalize direction
			float dirLenght = sqrt(dirX_new * dirX_new + dirY_new * dirY_new);
			if (dirLenght != 0)
			{
				dirX_new = dirX_new / dirLenght;
				dirY_new = dirY_new / dirLenght;
			}

			// get new pos by adding direction to old pos
			x += dirX_new;
			y += dirY_new;
			int newPosID = (int)(x) + (int)(y) * w;

			// check if droplet is still within the map
			if(!((int)x > 1 && (int)y > 1 && (int)x < w - 1 && (int)y < h - 1))
			{
				sand[oldPosID] += sediment;
				break;
			}

			// get height difference
			hdiff = stone[newPosID] + sand[newPosID] - stone[oldPosID] - sand[oldPosID];
			// calculate new carrying capacity
			capacity = minf(maxf(-hdiff, Pminslope),Pmaxslope) * speed * water * Pcapacity;
			
			// if drop carries less sediment then capacity, pick up sediment
			if (!(sediment > capacity || hdiff > 0))
			{
				// Pickup sediment from last position, but not more that the height difference
				float amount = minf((capacity - sediment) * Perosion, -hdiff);

				// pick up sediment from an area around the old pos (area we are leaving) using normal distribution
				// Make sure we aren't sampling outside the map, calculating minJ, maxJ and so on here lets us remove if (oldX + k >= 0 && oldY + j >= 0 && oldX + k < w - 0 && oldY + j < h - 0) from the inner loop
				int minJ = (oldY - radius < 0) * -oldY + !(oldY - radius < 0) * -radius; // Branchless version of: int minJ = (oldY - radius < 0) ? -oldY : -radius;
				int minI = (oldX - radius < 0) * -oldX + !(oldX - radius < 0) * -radius;
				int maxJ = (oldY + radius >= h) * (h - oldY - 1) + !(oldY + radius >= h) * radius;
				int maxI = (oldX + radius >= w) * (w - oldX - 1) + !(oldX + radius >= w) * radius;
				for (int j = minJ; j <= maxJ; j++)
				{
					for (int k = minI; k <= maxI; k++)
					{
						int index = (j + (int)radius) * diameter + (k + (int)radius);
						float temp_amount = amount * gaussianWeights[index];
						sand[oldPosID + k + j * w] = maxf(sand[oldPosID + k + j * w] - temp_amount, 0.f);
						stone[oldPosID + k + j * w] += minf(sand[oldPosID + k + j * w] - temp_amount, 0.f);
						sediment += temp_amount;
					}
				}
			}
			else // if drop carries more sediment then capacity
			{ 
				if (hdiff > 0)
				{ // uphill
					// deposit at old pos
					// fill the hole but not with more than hdiff
					float amount = minf(hdiff, sediment);
					sediment -= amount;
					sand[oldPosID] += amount;

				}
				
				{
					// drop (sediment - capacity)*Pdeposition at old pos
					float amount = (sediment - capacity) * Pdeposition;
					sediment -= amount;
					sand[oldPosID] += amount;

				}
				
				
			}

			// get new speed
			speed = sqrt(speed * speed + fabsf(hdiff) * Pgravity);
			// evaporate some water
			water = water * (1 - Pevaporation);
		}
		// printf("Step: %d, speed: %f, water: %f, capacity: %f, sediment: %f\n", step, speed, water, capacity, sediment);
		
		// Drop any remaining sediment
		if(((int)x > 1 && (int)y > 1 && (int)x < w - 1 && (int)y < h - 1))
		{
			sand[(int)x + (int)y * w] += sediment;
		}
	}

}


void oldErode(int w, int h, float* stone, float* sand)
{
	
	float Pminslope = 0.f;
	float Pmaxslope = 1.f;
	float Pcapacity = 2.f;
	float Pdeposition = 0.1f; // how much of surplus sediment is deposited
	float Perosion = 0.01f;	 // how much a droplet can erode a tile
	float Pgravity = 9.81f;
	int Pmaxsteps = 100; // max number of steps for a droplet
	float Pevaporation = 0.03f;
	float initialSpeed = 1.f;
	float initialWaterVolume = 10.f;
	float inertia = 0.5f;
	int numberOfDroplets = 1000;


	if(gaussianWeights[0] == 0.f){
		float sum = 0.f;
		// Fill the Gaussian weight table
		for (int j = -radius; j <= radius; j++) {
			for (int k = -radius; k <= radius; k++) {
				int index = (j + (int)radius) * diameter + (k + (int)radius);
				gaussianWeights[index] = expf(-(k * k + j * j) / s) / (M_PI * s);
				sum += gaussianWeights[index];
			}
		}
		printf("Gaussian weights sum: %f\n", sum);
	}

	for (int iter = 0; iter < numberOfDroplets; iter++)
	{
		float dirX_new = 0;
		float dirY_new = 0;
		float dirX_old = 0;
		float dirY_old = 0;
		float x = 0;
		float y = 0;
		float hdiff = 0;
		float water = initialWaterVolume;
		float speed = initialSpeed;
		float sediment = 0;
		float capacity = 0;
		int earlyTerminationCount = 0;
		// get random starting coordinates
		x = rand() % w;
		y = rand() % h;


		int step = 0;
		for (step = 0; step < Pmaxsteps; step++)
		{

			int oldPosID = (int)(x) + (int)(y) * w;
			int oldX = (int)(x);
			int oldY = (int)(y);

			// Early termination conditions:
			// 1. If water volume is too small to cause changes
			// 2. If speed is too low for meaningful movement
			// 3. If the droplet is stationary (no direction)
			if (capacity < 0.1f && sediment < 0.1f) {
				earlyTerminationCount++;
				if(earlyTerminationCount > 1){
					// printf("Terminating early at step %d\n", step);
					break;
				}
			}else{
				earlyTerminationCount = 0;
			}

			// get slope gradient
			float slopeX = stone[(oldX + 1) + (oldY) * w] + sand[(oldX + 1) + (oldY) * w] - stone[(oldX - 1) + (oldY) * w] - sand[(oldX - 1) + (oldY) * w]; // height difference
			float slopeY = stone[(oldX) + (oldY + 1) * w] + sand[(oldX) + (oldY + 1) * w] - stone[(oldX) + (oldY - 1) * w] - sand[(oldX) + (oldY - 1) * w]; // height difference
			// get new direction
			dirX_new = dirX_new * inertia - slopeX * (1 - inertia);
			dirY_new = dirY_new * inertia - slopeY * (1 - inertia);

			// normalize direction
			float dirLenght = sqrt(dirX_new * dirX_new + dirY_new * dirY_new);
			if (dirLenght != 0)
			{
				dirX_new = dirX_new / dirLenght;
				dirY_new = dirY_new / dirLenght;
			}

			// get new pos by adding direction to old pos
			x += dirX_new;
			y += dirY_new;
			int newPosID = (int)(x) + (int)(y) * w;

			// check if droplet is still within the map
			if(!((int)x > 1 && (int)y > 1 && (int)x < w - 1 && (int)y < h - 1))
			{
				sand[oldPosID] += sediment;
				break;
			}

			// get height difference
			hdiff = stone[newPosID] + sand[newPosID] - stone[oldPosID] - sand[oldPosID];
			// calculate new carrying capacity
			capacity = minf(maxf(-hdiff, Pminslope),Pmaxslope) * speed * water * Pcapacity;
			
			// if drop carries less sediment then capacity, pick up sediment
			if (!(sediment > capacity || hdiff > 0))
			{
				// get std::min((c-sediment)*Perosion,-hdiff) sediment from old pos
				float amount = minf((capacity - sediment) * Perosion, -hdiff);
				// sediment += amount;


				// pick up sediment from an area around the old pos (area we are leaving) using normal distribution
				// Make sure we aren't sampling outside the map, calculating minJ, maxJ and so on here lets us remove if (oldX + k >= 0 && oldY + j >= 0 && oldX + k < w - 0 && oldY + j < h - 0) from the inner loop
				int minJ = (oldY - radius < 0) * -oldY + !(oldY - radius < 0) * -radius; // Branchless version of: int minJ = (oldY - radius < 0) ? -oldY : -radius;
				int minI = (oldX - radius < 0) * -oldX + !(oldX - radius < 0) * -radius;
				int maxJ = (oldY + radius >= h) * (h - oldY - 1) + !(oldY + radius >= h) * radius;
				int maxI = (oldX + radius >= w) * (w - oldX - 1) + !(oldX + radius >= w) * radius;
				for (int j = minJ; j <= maxJ; j++)
				{
					for (int k = minI; k <= maxI; k++)
					{
						int index = (j + (int)radius) * diameter + (k + (int)radius);
						float temp_amount = amount * gaussianWeights[index];
						sand[oldPosID + k + j * w] = maxf(sand[oldPosID + k + j * w] - temp_amount, 0.f);
						stone[oldPosID + k + j * w] += minf(sand[oldPosID + k + j * w] - temp_amount, 0.f);
						sediment += temp_amount;
					}
				}
			}
			else // if drop carries more sediment then capacity
			{ 
				if (hdiff > 0)
				{ // uphill
					// deposit at old pos
					// fill the hole but not with more than hdiff
					float amount = minf(hdiff, sediment);
					sediment -= amount;
					sand[oldPosID] += amount;

				}
				
				{
					// drop (sediment - capacity)*Pdeposition at old pos
					float amount = (sediment - capacity) * Pdeposition;
					sediment -= amount;
					sand[oldPosID] += amount;

				}
				
				
			}

			// get new speed
			speed = sqrt(speed * speed + fabsf(hdiff) * Pgravity);
			// evaporate some water
			water = water * (1 - Pevaporation);
		}
		// printf("Step: %d, speed: %f, water: %f, capacity: %f, sediment: %f\n", step, speed, water, capacity, sediment);
		
		// Drop any remaining sediment
		if(((int)x > 1 && (int)y > 1 && (int)x < w - 1 && (int)y < h - 1))
		{
			sand[(int)x + (int)y * w] += sediment;
		}
	}


}


// ---------------------------------------------------------------------------
// Scenario maps. u runs from the back corner (0,0) to the front corner (w,h) of the default view,
// v across it, both in tiles.
// ---------------------------------------------------------------------------

static void clearMap(Map* map, int w, int h)
{
	fluid_t empty = {0};
	for (int i = 0; i < w * h; i++){
		map->stone[i] = 0.f; map->sand[i] = 0.f;
		map->water[i] = empty; map->lava[i] = empty; map->mist[i] = empty;
		map->foamLevel[i] = 0.f; map->lavaFoamLevel[i] = 0.f; map->susSed[i] = 0.f; map->wetMap[i] = 0;
	}
}

// River through rolling hills, flowing from the back corner to the front corner.
// Returns the channel centre offset function via *phase (used for the water source).
void generateStreamTerrain(int w, int h, Map* map, float seed)
{
	clearMap(map, w, h);
	float L = sqrtf((float)(w * w + h * h));
	for (int y = 0; y < h; y++){
		for (int x = 0; x < w; x++){
			float u = (x + y) / sqrtf(2.f), v = (x - y) / sqrtf(2.f); // along / across the valley
			float t = u / (L * 0.7071f * 1.41f);                       // 0 back .. 1 front
			float centre = 28.f * sinf(u * 0.022f + seed) + 10.f * stb_perlin_noise3(u * 0.01f, seed, 0.f, 0, 0, 0);
			float d = (v - centre);
			float hills = 0.f, amp = 1.f, f = 1.f;
			for (int o = 0; o < 5; o++, amp *= 0.5f, f *= 2.f)
				hills += amp * stb_perlin_noise3(x * 0.012f * f, y * 0.012f * f, seed * 3.f, 0, 0, 0);
			float valley = 1.f - expf(-(d * d) / (2.f * 38.f * 38.f));       // 0 in the valley .. 1 on the hills
			float base = 46.f - 34.f * t;                                      // downhill toward the front
			float ground = base + valley * (18.f + 22.f * hills) + 3.f * hills;
			float channel = 7.f * expf(-(d * d) / (2.f * 5.5f * 5.5f));        // river bed
			float surface = maxf(ground - channel, 1.f);
			// sandy banks and valley floor, rock on the hills
			float sandDepth = clampf(3.5f * (1.f - valley) + 1.5f * expf(-(d * d) / (2.f * 12.f * 12.f)), 0.f, 4.f);
			map->sand[x + y * w] = sandDepth;
			map->stone[x + y * w] = maxf(surface - sandDepth, 0.f);
			// start with water already in the channel
			map->water[x + y * w].depth = maxf((ground - 4.f) - surface, 0.f) * 0.8f;
		}
	}
}

// Dunes falling to a beach and the sea at the front of the map.
void generateBeachTerrain(int w, int h, Map* map, float seed, float seaLevel)
{
	clearMap(map, w, h);
	for (int y = 0; y < h; y++){
		for (int x = 0; x < w; x++){
			float u = (x + y) / (float)(w + h);                    // 0 back .. 1 front
			float wob = 0.05f * stb_perlin_noise3(x * 0.01f, y * 0.01f, seed, 0, 0, 0);
			float s = u + wob;
			// land: high dunes at the back, a gentle beach, then a sloping sea floor
			float ground;
			if (s < 0.45f)      ground = seaLevel + 6.f + (0.45f - s) * 70.f;
			else if (s < 0.62f) ground = seaLevel + 6.f - (s - 0.45f) / 0.17f * 8.f;   // beach slope
			else                ground = seaLevel - 2.f - (s - 0.62f) * 45.f;          // sea floor
			ground = maxf(ground, 1.f);
			float dunes = 0.f;
			if (s < 0.5f) dunes = (stb_perlin_ridge_noise3(x / 70.f, y / 70.f, seed, 2.f, 0.5f, 1.f, 3, 0, 0, 0)) * 7.f * clampf((0.5f - s) * 8.f, 0.f, 1.f);
			float rock = maxf(stb_perlin_noise3(x * 0.02f, y * 0.02f, seed + 9.f, 0, 0, 0) - 0.35f, 0.f) * 40.f * (1.f - u);
			map->sand[x + y * w] = 4.f + dunes;
			map->stone[x + y * w] = maxf(ground - 4.f + rock, 0.f);
			float surface = map->stone[x + y * w] + map->sand[x + y * w];
			map->water[x + y * w].depth = maxf(seaLevel - surface, 0.f);
		}
	}
}
