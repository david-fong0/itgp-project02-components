# Escape Through Time — Component-Based Game Demo

A small SDL2 2D action-platformer prototype built around a component-based game architecture. The project adapts the *Escape Through Time* premise into one compact playable level, **Timekeeper**.

## Features
 
- **Component-based architecture:** Each `GameObject` owns a vector of components.
- **Component interface:** Abstract `Component` class with `update()`, `draw()`, and `parent()` functions.
- **Box2D physics:** Uses Box2D 3.1.1 for gravity, collision detection, dynamic bodies, and static platforms.
- **BodyComponent:** Connects Box2D physics bodies to SDL game objects through Box2D user data and synchronizes position and velocity.
- **Physics queries:** Uses Box2D raycasting to detect surfaces beneath the player.
- **Runtime physics objects:** Supports spawning and removing dynamic physics objects while the game is running.
- **Forces and velocity:** Uses Box2D forces and linear velocity for movement and jumping.
- **SpriteComponent:** Draws game objects using SDL2, including loaded image textures.
- **AssetManager:** Loads BMP images from the assets folder and stores textures in a `std::map` using their filenames as keys.
- **View class:** Implements a camera that follows the player and transforms world coordinates into screen coordinates.
- **ControllerComponent:** Supports keyboard movement, jumping, and sword attacks.
- **PatrolComponent:** Allows enemies to patrol between horizontal boundaries.
- **ChaseComponent:** Allows enemies to pursue the player within a detection radius.
- **CombatComponent:** Handles player and enemy health, contact damage, attack cooldowns, and enemy defeat.
- **ComponentFactory:** Reads YAML configuration and creates components using a registry map.
- **Frame rate management:** Supports a configurable target FPS and waits when frames finish early.
- **Delta time:** Tracks elapsed frame time for consistent movement and physics.
- **HUD:** Displays the player's health.
- **Sound effects:** Uses SDL2_mixer to play sounds for jumping, sword swings, enemy hits and defeats, player damage, winning, and losing.
- **Background music:** Loops during gameplay and stops when the player dies.
- **AudioManager:** Loads WAV files from `assets/sounds` and stores them in a `std::map` using their filenames as keys.
- **Save and load:** Saves player and enemy positions and health to a YAML file, and keeps defeated enemies defeated after loading.
- **Restart:** Reloads the level without closing the game.

## Controls
 
- **A / D** or **Left / Right:** Move
- **Space**, **W**, or **Up:** Jump
- **J:** Sword attack
- **K:** Apply a rightward physics force
- **L:** Raycast downward to detect a surface
- **E:** Spawn a dynamic physics object
- **X:** Remove the most recently spawned physics object
- **F5:** Save the game
- **F9:** Load the saved game
- **R:** Restart the level
- **Esc:** Quit

## Build and Run (VS Code + MSYS2 UCRT64)
 
Install the required packages in the MSYS2 UCRT64 terminal:
 
```bash
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-SDL2 mingw-w64-ucrt-x86_64-SDL2_mixer mingw-w64-ucrt-x86_64-yaml-cpp mingw-w64-ucrt-x86_64-box2d pkgconf make
```
 
Open a terminal in the project directory and run:
 
```bash
make
./EscapeThroughTime.exe
```
 
Run the program from the project root because it loads the level, images, sounds, and music from the relative `assets` directory.

## Configuration

The target frame rate can be changed in `main.cpp`:

```cpp
Engine::setTargetFPS(60);
```

The number can be changed to another positive value to adjust the target FPS.

The AssetManager automatically scans the `assets` directory for BMP files. Each image is stored using its filename without the extension as its key. For example, `player.bmp` can be retrieved using:

```cpp
AssetManager::get("player");
```

The level configuration is stored in `assets/level1.yaml`, where game objects and their components are defined.

## Audio
 
Sound effects are WAV files in `assets/sounds`: `jump`, `swing`, `hit`, `enemy_die`, `hurt`, `win`, and `lose`. Replace a file with another WAV of the same name to change that sound.
 
Background music is loaded from `assets/Timekeeper.mp3`.
 
## Saving and Loading
 
Press **F5** to write the current state to `savegame.yaml` in the project root, and **F9** to restore it. The save holds each living character's `id`, position, and health. Loading rebuilds the level from `assets/level1.yaml` and then applies the saved values, so any enemy missing from the save stays defeated. Saving is disabled after the player dies. Spawned physics objects are not saved.

## Architecture Notes
 
`GameObject::add<T>(args...)` constructs a component with its owning `GameObject` and appends it to the component vector. `get<T>()` searches by dynamic type and returns a non-owning pointer or `nullptr`.
 
The `ComponentFactory` uses a registry map to associate each component type name in the YAML file with a function that creates and configures that component.

## Box2D Physics Integration

The game uses Box2D 3.1.1 for its physics simulation.

- The physics world is initialized by the Engine with downward gravity.
- Game objects use dynamic Box2D bodies, while the ground and platforms use static bodies.
- A conversion scale of 100 pixels per meter keeps physics calculations separate from SDL screen coordinates.
- Each frame, the engine updates game objects, steps the Box2D simulation, and synchronizes physics positions back to the game objects.
- Box2D body user data stores a pointer to the owning GameObject.
- Contact data is used to determine when objects are grounded.
- A downward raycast demonstrates Box2D collision queries.
- Physics objects can be created and removed during gameplay.