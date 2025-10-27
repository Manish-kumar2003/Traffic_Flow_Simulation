# NaSch Traffic Simulation (Parallel Version)

### Authors
- **Manish Kumar** – 2023BCD0032  
- **Aditya Gupta** – 2023BCS0125  

-----------

## Overview
This project is a **parallelized simulation** of the *Nagel–Schreckenberg (NaSch) traffic flow model*, built with **C++**, **OpenMP**, and **SDL2**.

In simple terms — it simulates how cars move across multiple lanes: accelerating, slowing down, overtaking, and avoiding collisions — just like in real-world traffic.  
By parallelizing the computation, the simulation runs much faster on multicore CPUs while maintaining realistic behavior.

-----------

## Key Features
- **Parallel Processing and Computations:** using OpenMP for better speed and scalability.
- **Real-Time Visualisation & Graphics:** powered by SDL2 graphics. 
- **Configurable Parameters:** control lane length, density, and speed.
- **Smart car Behavior:** with acceleration, braking, and random slowdowns. 
- **Optimized memory layout:** to prevent false sharing and improve cache performance.  

-----------

# How to Clone
To get started, clone this repository and move into the project folder:

# Clone the repository
git clone https://github.com/Manish-kumar2003/Traffic_Flow_Simulation.git
# Navigate into the directory
cd Traffic_Flow_Simulation

If you downloaded the source code as a ZIP file instead:

    Extract it to a preferred location.
    Open a terminal in that directory to continue with the compilation steps below.

-----------

## How to Compile and Run

### General Command
(Replace <path_to_include> and <path_to_lib> with your system’s SDL2 include and library paths.)
--- bash ---
g++ -O2 -fopenmp -std=c++17 NaSch_traffic_sim.cpp -o NaSch_traffic_sim \
    -I<path_to_include> -L<path_to_lib> -lSDL2


# macOS Setup
1. Install SDL2:
        brew install sdl2

2. Compile the program: (assuming Homebrew installed SDL2 in the default location.)
        g++ -O2 -fopenmp fileName.cpp -o fileName \
        -I/opt/homebrew/include \
        -L/opt/homebrew/lib -lSDL2 \
        -std=c++17

3. Run the simulation:
        ./fileName

# Linux Setup
1. Install dependencies:
        sudo apt update
        sudo apt install g++ libsdl2-dev libomp-dev -y

2. Compile:
        g++ -O2 -fopenmp -std=c++17 NaSch_traffic_sim.cpp -o NaSch_traffic_sim -lSDL2

3. Run:
        ./NaSch_traffic_sim

# Windows Setup (MinGW or WSL)
## --------- Option 1 — MinGW: ------------

Download SDL2 development libraries from
        👉https://github.com/libsdl-org/SDL/releases

Copy:
        Headers to: C:\mingw64\include\SDL2
        Libraries to: C:\mingw64\lib

Compile:
        g++ -O2 -fopenmp -std=c++17 NaSch_traffic_sim.cpp -o NaSch_traffic_sim \
        -lmingw32 -lSDL2main -lSDL2     
Run:
        NaSch_traffic_sim.exe

## --------- Option 2 — WSL (Recommended) ---------
    Use Ubuntu on WSL and follow the Linux instructions above.

-----------


# Required Assets
Make sure to include these image files in an images/ folder next to executable:
    images/
    ├── car_red.bmp
    ├── car_blue.bmp
    └── car_green.bmp

-----------

# Command-Line Parameters
You can optionally specify the lane length and traffic density when running:

    ./NaSch_traffic_sim [lane_length] [density]

for example -

    ./NaSch_traffic_sim 20000 0.25

| Parameter     | Meaning                                      | Default |
| ------------- | -------------------------------------------- | ------- |
| `lane_length` | Number of cells per lane                     | 10000   |
| `density`     | Fraction of cells initially occupied by cars | 0.25    |
--------------------------------------------------------------------------

-----------

# Expected Output

- Multi-lane traffic visualization with moving cars
- Lane-changing and collision-avoidance behavior
- Console output reporting average parallel computation time:

        Parallel simulation time (average): X.XXXX seconds
-----------

# Behind the Scenes
The simulation follows the Nagel–Schreckenberg traffic model, extended for multiple lanes and parallel execution.

Key Phases:
Data Preparation – Sort cars by position and compute distances to neighboring vehicles.
Parallel Update – Each thread calculates new speed, lane, and position for its subset of cars.
Conflict Resolution & Rendering – Collisions are resolved, and results are drawn on screen using SDL2.

-----------

# Troubleshooting

| Problem                               | Fix                                     |
|---------------------------------------|-----------------------------------------|
| fatal error: SDL2/SDL.h: No such file | Make sure libsdl2-dev (Linux) or        |
|             or directory              | brew install sdl2 (macOS) is installed  |
|---------------------------------------|-----------------------------------------|
| undefined reference to 'SDL_*'        | Add -lSDL2 (or -lSDL2main -lmingw32 on  |
|                                       | Windows).                               |
|---------------------------------------|-----------------------------------------|
| Simulation window doesn’t appear      | Ensure you’re not running via SSH or    |
|                                       | headless mode — SDL2 needs a GUI        |
|                                       | environment.                            |
----------------------------------------|------------------------------------------

-----------

# License
This project is for academic and educational use only as part of university coursework.
