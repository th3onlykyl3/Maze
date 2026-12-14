# Maze
# 3D OpenGL Maze Explorer

An interactive 3D maze game developed in C++ using OpenGL, GLEW, and freeglut for **CS 420 (Computer Graphics)**. Built on a $100 \times 100$ (or larger) multi-room grid, the application renders a simultaneous first-person immersed view alongside a real-time overhead minimap.

## Features
*(Keep the 5 extensions you implemented and remove the ones you skipped)*

* **Dual-View Rendering & Minimap:** Displays a first-person 3D perspective alongside a draggable overhead view (or secondary window) with a directional indicator showing the player's current heading.
* **Dynamic Environment & Rolling Spheres:** Populates rooms with static obstacles and two autonomous spheres that continuously roll through the maze.
* **Collision Detection & Response:** Implements bounding-based collision logic to prevent clipping through walls and handle entity interactions.
* **Smooth Rotational & Gaming Controls:** Supports $1/16$-turn incremental camera rotations via arrow keys alongside standard movement bindings.
* **Zombie Pursuit AI:** Features an autonomous "zombie" entity capable of phasing through walls to slowly track the player, triggering a game-over state upon contact.
* **Multi-Source Lighting:** Combines fixed ambient/positional light sources with a dynamic moving light source to illuminate the 3D geometry.
* **Realistic Texture Mapping:** Applies UV texture mapping across walls, floors, obstacles, and entities for visual depth.

## Controls
*(Update these keys to match your final bindings)*

| Key | Action |
| :--- | :--- |
| `W` / `Up Arrow` | Move forward |
| `S` / `Down Arrow` | Move backward |
| `A` / `D` | Strafe left / right |
| `Left Arrow` / `Right Arrow` | Rotate view left / right ($22.5^\circ$ / $\frac{1}{16}$ turn) |
| `Mouse Drag` | Reposition overhead minimap *(if implemented)* |
| `Esc` / `Q` | Exit application |

## Build & Run

### Prerequisites
* C++ Compiler (`g++` or `clang++`)
* OpenGL, GLEW, and freeglut libraries

### Compilation (Linux / macOS)
```bash
g++ -o maze_game main.cpp -lGL -lGLU -lglut -lGLEW
./maze_game
