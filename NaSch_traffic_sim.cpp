/*
================================================================================
    NaSch Traffic Simulation (Parallel Version)
================================================================================

Compile Using:
    g++-15 -O2 -fopenmp NaSch_traffic_sim.cpp -o NaSch_traffic_sim \
    -I/opt/homebrew/include \
    -L/opt/homebrew/lib -lSDL2 \
    -std=c++17

Run Using:
    ./NaSch_traffic_sim

--------------------------------------------------------------------------------
    Authors:
        Manish Kumar  - 2023BCD0032
        Aditya Gupta  - 2023BCS0125
================================================================================
*/

#include <SDL2/SDL.h>
#include <vector>
#include <random>
#include <iostream>
#include <algorithm>
#include <ctime>
#include <omp.h>

using namespace std;

// Simulation parameters
const int DEFAULT_LANE_LENGTH=10000;
const int numLanes=6;
const int CELL_SIZE=30;
const int WINDOW_H=500;
const int FPS=10;
double DENSITY=0.25;

const int MAX_SPEED=3;
const double P_RANDOM=0.1;
const int CAR_LENGTH_CELLS=2;

SDL_Texture* carTextures[3];

// Car representation
struct Car 
{
    int lane;
    int pos;
    int speed;
    int maxSpeed;
    int color;
};

// Next move for a car - pad/aligned to avoid false sharing
struct alignas(64) NextMove 
{
    int nextLane;
    int nextPos;
    int newSpeed;
    int _pad[13];
};
static_assert(sizeof(NextMove)%64==0, "NextMove should be multiple of 64 bytes");

// Per-lane info
struct LaneInfo 
{
    int distanceAhead;
    int speedAhead;
    int distanceBehind;
};

int clamp_int(int val, int minVal, int maxVal) 
{
    return max(minVal, min(val, maxVal));
}

int calculateEmptyGap(int posA, int posB, int length) 
{
    int headA=posA+CAR_LENGTH_CELLS-1;
    int total_distance=(posB-headA+length)%length;
    int gap=total_distance-1;
    return max(0, gap);
}

int main(int argc, char** argv) 
{
    int currentLaneLength=DEFAULT_LANE_LENGTH;
    if (argc>=2) currentLaneLength=clamp_int(stoi(argv[1]), 10, 2000000);
    if (argc>=3) DENSITY=stod(argv[2]);

    const int WINDOW_W=currentLaneLength*CELL_SIZE;
    const int laneHeight=WINDOW_H/numLanes;

    const char* carFiles[3]={
        "images/car_red.bmp",
        "images/car_blue.bmp",
        "images/car_green.bmp"
    };

    if (SDL_Init(SDL_INIT_VIDEO)!=0) 
    {
        cerr<<"SDL_Init Error: "<<SDL_GetError()<<endl;
        return 1;
    }

    SDL_Window* window=SDL_CreateWindow(
        "NaSch Traffic Simulation (Parallel-Optimized)",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        WINDOW_W, WINDOW_H, 0
    );
    if (!window) 
    {
        cerr<<"SDL_CreateWindow Error: "<<SDL_GetError()<<endl;
        SDL_Quit();
        return 1;
    }

    SDL_Renderer* renderer=SDL_CreateRenderer(
        window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC
    );
    if (!renderer) 
    {
        cerr<<"SDL_CreateRenderer Error: "<<SDL_GetError()<<endl;
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    for (int i=0; i<3; i++) 
    {
        SDL_Surface* surf=SDL_LoadBMP(carFiles[i]);
        if (!surf) 
        {
            cerr<<"Failed to load "<<carFiles[i]<<", using fallback.\n";
            carTextures[i]=nullptr;
        } 
        else 
        {
            carTextures[i]=SDL_CreateTextureFromSurface(renderer, surf);
            SDL_FreeSurface(surf);
        }
    }

    mt19937 rng_initial((unsigned)time(nullptr));
    uniform_real_distribution<double> dist_initial(0.0, 1.0);

    vector<Car> cars;
    cars.reserve((size_t)(currentLaneLength*numLanes*DENSITY/CAR_LENGTH_CELLS*1.2));

    for (int lane=0; lane<numLanes; lane++) 
    {
        for (int pos=0; pos<currentLaneLength; pos+=CAR_LENGTH_CELLS) 
        {
            if (dist_initial(rng_initial)<DENSITY) 
            {
                Car c;
                c.lane=lane;
                c.pos=pos;
                c.color=rng_initial()%3;
                c.speed=rng_initial()%(MAX_SPEED+1);
                c.maxSpeed=MAX_SPEED;
                cars.push_back(c);
            }
        }
    }

    bool running=true, paused=false;
    SDL_Event event;

    vector<NextMove> nextStates(cars.size());
    vector<LaneInfo> currentLaneInfo(cars.size());
    vector<LaneInfo> leftLaneInfo(cars.size());
    vector<LaneInfo> rightLaneInfo(cars.size());

    omp_set_dynamic(0);
    int maxThreads=omp_get_max_threads();

    double startTime=0.0, endTime=0.0;
    double totalTime=0.0;
    int frameCount=0;

    while (running) 
    {
        frameCount++;
        while (SDL_PollEvent(&event)) 
        {
            if (event.type==SDL_QUIT) running=false;
            if (event.type==SDL_KEYDOWN) 
            {
                if (event.key.keysym.sym==SDLK_ESCAPE) running=false;
                if (event.key.keysym.sym==SDLK_SPACE) paused=!paused;
            }
        }

        if (!paused) 
        {
            vector<vector<int>> car_indices_by_lane(numLanes);
            for (size_t i=0; i<cars.size(); ++i)
                car_indices_by_lane[cars[i].lane].push_back((int)i);

            for (int l=0; l<numLanes; ++l) 
            {
                auto &indices=car_indices_by_lane[l];
                sort(indices.begin(), indices.end(), [&](int a, int b)
                {
                    return cars[a].pos<cars[b].pos;
                });
            }

            for (int l=0; l<numLanes; ++l) 
            {
                const auto& indices=car_indices_by_lane[l];
                size_t n=indices.size();
                if (n==0) continue;
                for (size_t j=0; j<n; ++j) 
                {
                    int cur_idx=indices[j];
                    int ahead_idx=indices[(j+1)%n];
                    int behind_idx=indices[(j+n-1)%n];

                    const Car& cur=cars[cur_idx];
                    const Car& ahead=cars[ahead_idx];
                    const Car& behind=cars[behind_idx];

                    LaneInfo info;
                    info.distanceAhead=calculateEmptyGap(cur.pos, ahead.pos, currentLaneLength);
                    info.speedAhead=ahead.speed;
                    info.distanceBehind=calculateEmptyGap(behind.pos, cur.pos, currentLaneLength);
                    currentLaneInfo[cur_idx]=info;
                }
            }

            auto calculateTargetLaneInfo=[&](int targetLane, int checkPos)->LaneInfo 
            {
                LaneInfo info{currentLaneLength, 0, currentLaneLength};
                if (targetLane<0 || targetLane>=numLanes) return info;
                const auto& indices=car_indices_by_lane[targetLane];
                size_t n=indices.size();
                if (n==0) return info;

                auto it=upper_bound(indices.begin(), indices.end(), checkPos,
                    [&](int pos, int idx)
                    {
                        return pos<cars[idx].pos;
                    });

                int idx_ahead=(it==indices.end()) ? indices[0] : *it;
                int idx_behind=(it==indices.begin()) ? indices.back() : *(--it);

                const Car& ahead=cars[idx_ahead];
                const Car& behind=cars[idx_behind];

                info.distanceAhead=calculateEmptyGap(checkPos, ahead.pos, currentLaneLength);
                info.speedAhead=ahead.speed;
                info.distanceBehind=calculateEmptyGap(behind.pos, checkPos, currentLaneLength);
                return info;
            };

            for (size_t i=0; i<cars.size(); ++i) 
            {
                leftLaneInfo[i]=calculateTargetLaneInfo(cars[i].lane-1, cars[i].pos);
                rightLaneInfo[i]=calculateTargetLaneInfo(cars[i].lane+1, cars[i].pos);
            }

            startTime=omp_get_wtime();

#pragma omp parallel
            {
                int tid=omp_get_thread_num();
                mt19937 rng_local((unsigned)time(nullptr)+1469598103934665603ULL*(unsigned)tid);
                uniform_real_distribution<double> dist_local(0.0, 1.0);

#pragma omp for schedule(static)
                for (int i=0; i<(int)cars.size(); ++i) 
                {
                    const Car& c=cars[i];
                    NextMove nm;
                    nm.nextLane=c.lane;
                    nm.nextPos=c.pos;
                    nm.newSpeed=c.speed;

                    int gap=currentLaneInfo[i].distanceAhead;
                    int newSpeed=min(c.speed+1, c.maxSpeed);
                    newSpeed=min(newSpeed, gap);

                    bool forcedSlow=(c.speed>newSpeed);
                    int finalSpeed=newSpeed;
                    int finalLane=c.lane;

                    auto getPotentialSpeed=[&](const LaneInfo& info)
                    {
                        int potential=min(c.speed+1, c.maxSpeed);
                        potential=min(potential, info.distanceAhead);
                        return potential;
                    };
                    auto isSafe=[&](const LaneInfo& info)
                    {
                        return info.distanceBehind>=MAX_SPEED;
                    };

                    if (forcedSlow) 
                    {
                        if (c.lane>0) 
                        {
                            const LaneInfo& L=leftLaneInfo[i];
                            int vL=getPotentialSpeed(L);
                            if (isSafe(L) && vL>finalSpeed) 
                            {
                                finalSpeed=vL;
                                finalLane=c.lane-1;
                            }
                        }
                        if (c.lane<numLanes-1) 
                        {
                            const LaneInfo& R=rightLaneInfo[i];
                            int vR=getPotentialSpeed(R);
                            if (isSafe(R) && vR>finalSpeed) 
                            {
                                finalSpeed=vR;
                                finalLane=c.lane+1;
                            }
                        }
                    }

                    if (dist_local(rng_local)<P_RANDOM && finalSpeed>0) finalSpeed--;

                    nm.newSpeed=finalSpeed;
                    nm.nextPos=(c.pos+finalSpeed)%currentLaneLength;
                    nm.nextLane=finalLane;
                    nextStates[i]=nm;
                }

#pragma omp single
                {
                    vector<vector<int>> occupied(numLanes, vector<int>(currentLaneLength, -1));
                    for (size_t i=0; i<cars.size(); ++i) 
                    {
                        int lane=nextStates[i].nextLane;
                        int pos=nextStates[i].nextPos;
                        bool collision=false;

                        for (int k=0; k<CAR_LENGTH_CELLS; ++k) 
                        {
                            int p=(pos+k)%currentLaneLength;
                            if (occupied[lane][p]!=-1) 
                            {
                                collision=true;
                                break;
                            }
                        }

                        if (!collision) 
                        {
                            for (int k=0; k<CAR_LENGTH_CELLS; ++k)
                                occupied[lane][(pos+k)%currentLaneLength]=(int)i;
                        } 
                        else 
                        {
                            nextStates[i].nextLane=cars[i].lane;
                            nextStates[i].nextPos=cars[i].pos;
                            nextStates[i].newSpeed=0;
                        }
                    }
                }

#pragma omp for schedule(static)
                for (int i=0; i<(int)cars.size(); ++i) 
                {
                    cars[i].lane=nextStates[i].nextLane;
                    cars[i].pos=nextStates[i].nextPos;
                    cars[i].speed=nextStates[i].newSpeed;
                }
            }

            endTime=omp_get_wtime();
            if (frameCount>10 && frameCount<200)
                totalTime+=(endTime-startTime);
        }

        SDL_SetRenderDrawColor(renderer, 60, 60, 60, 255);
        SDL_RenderClear(renderer);

        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
        for (int l=1; l<numLanes; ++l) 
        {
            int y=l*laneHeight;
            for (int x=0; x<WINDOW_W; x+=30)
                SDL_RenderDrawLine(renderer, x, y, x+15, y);
        }

        int carPixelLength=(int)(CELL_SIZE*(CAR_LENGTH_CELLS-0.2));
        for (Car& c : cars) 
        {
            SDL_Rect r={
                c.pos*CELL_SIZE+2,
                c.lane*laneHeight+2,
                carPixelLength-4,
                laneHeight-4
            };
            SDL_RenderCopyEx(renderer, carTextures[c.color], NULL, &r, 90, NULL, SDL_FLIP_NONE);
        }

        SDL_RenderPresent(renderer);
        SDL_Delay(1000/FPS);
    }

    double avgTime=totalTime/(200-10);
    cout<<"Authors:\nAditya Gupta - 2023BCS0125\nManish Kumar - 2023BCD0032\n";
    cout<<"Parallel simulation time (average): "<<avgTime<<" seconds\n";

    for (int i=0; i<3; i++)
        if (carTextures[i]) SDL_DestroyTexture(carTextures[i]);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();

    return 0;
}
