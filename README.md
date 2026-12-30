<div align="center">

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="assets/brand/boron-logo-pack/svg/boron-mark-white-transparent.svg">
  <img src="assets/brand/boron-logo-pack/svg/boron-mark-black-transparent.svg" width="96" alt="Boron logo">
</picture>

# Boron

![Status: alpha](https://img.shields.io/badge/status-alpha-orange)
[![License: GPL-3.0-or-later](https://img.shields.io/badge/license-GPL--3.0--or--later-blue)](LICENSE)

![macOS: tested](https://img.shields.io/badge/macOS-tested-brightgreen)
![Windows: upcoming](https://img.shields.io/badge/Windows-upcoming-lightgrey)
![Linux: upcoming](https://img.shields.io/badge/Linux-upcoming-lightgrey)

### Bring your 3D model. Train its brain. On the computer you already have.

A desktop studio for machines that move. Snap motors onto a model, draw its neural network,<br>
let it practice, and watch it learn. No robot code to write, no high-end GPU to buy.

[Body](#give-it-a-body) · [Brain](#draw-its-brain) · [World](#give-it-a-world) · [Training](#let-it-practice) · [AI agents](#bring-your-ai-agent) · [Real motors](#take-it-to-real-motors) · [Robots](#five-robots-to-start-from) · [Build it](#build-it)

<img src="docs/readme/rocket-landing.webp" width="100%" alt="A rocket falls towards a landing pad between sand dunes, brakes and lands upright, driven by a trained neural network">

</div>

### Nobody programmed this landing. It was learned.

A neural network trained in Boron flies all seven motors, and the panel on the right shows every move it makes.

| **5 minutes** | **92 of 100** | **301×** |
| :---: | :---: | :---: |
| of training on a MacBook Pro (M2 Pro) | test flights landed upright on the pad | faster than real time while training, 10 rockets together |

<sub>Real recordings from Boron. The frames, the glow, the flame color and the light in the wires were added for this page.</sub>

## Give it a body

Import a 3D model (`.glb`, `.gltf`, `.obj` or `.stl`) and snap virtual motors and sensors right onto it.

<img src="docs/readme/build-the-body.webp" width="100%" alt="The rocket in the 3D editor, with an icon for each motor and sensor and the settings of its main engine">

- **Motors:** thrusters, hinges and pistons, with force, limits and delay like the real ones.
- **Sensors:** ray fans, sonar, radar, altimeters, depth grids, object trackers and accelerometers. New ones start with the noise, delays and blind spots that data sheets of real sensors give.

## Draw its brain

Sensors on the left, motors on the right. What happens in between is yours to draw.

<img src="docs/readme/draw-the-brain.webp" width="100%" alt="A neural network as connected blocks: camera, goal, body and joint readings each go through their own branch, join, pass a memory and a reflex path, and end in six leg motors">

An example for a walking robot. Its camera, goal, balance and joints each get their own branch, then a memory and a reflex path decide together what six leg motors do.

- **Mistakes show up while you draw.** Each block shows how many numbers go in and come out, and Boron tells you when two don't fit.
- **It becomes real PyTorch.** One click turns the drawing into code you can read and keep.

**It doesn't have to be big.** This is the whole network that lands the rocket:

<img src="docs/readme/rocket-brain.webp" width="100%" alt="The rocket's neural network: six blocks in a row between its sensors and its seven motors">

## Give it a world

A robot that has only seen a flat floor has only learned a flat floor.

<img src="docs/readme/terrains.webp" width="100%" alt="The ground under a maze changes from rocks to desert, moon, mountains and meadow, then a brush raises two hills">

- **Six ready-made terrains, one click each.** Starts, goals and walls get level ground by themselves.
- **Six brushes** to raise, smooth, flatten, roughen, ramp and stamp the ground, as in a game engine.
- **It is real ground, not a backdrop.** Wheels, feet and distance sensors meet the same surface you see.

## Let it practice

Say what counts as success with simple numbers: progress, a soft landing, a steady walk. Then press **Start Training** and watch up to 8 robots side by side.

<img src="docs/readme/training.webp" width="100%" alt="Eight rockets coming down on their pads side by side, next to the curves of their score and success rate">

- **No reward code to write.** Boron turns your numbers into rewards.
- **It runs in the background.** Close the studio and the training keeps going.
- **The brain is yours.** Export it as PyTorch and ONNX files that run without Boron.

## Bring your AI agent

Say what you want in the AI app you already use. It works on the project that is open in Boron, and you watch it happen.

<img src="docs/readme/ai-agent.webp" width="100%" alt="Antigravity is asked for taller and more trees between the spawn points and the destination, and 14 trees stand in the open Boron project">

One request, four minutes, 14 trees. The agent measured the ground, set every trunk into the slope and kept the starts and the goal clear.

- **It measures instead of guessing.** Boron gives it numbers, not screenshots: sizes, distances, slopes, what a sensor sees, what floats or is stuck.
- **It knows the whole robot.** Parts, motors, sensors, the network, settings, rewards and how the last training went.
- **You keep control.** Every change can be undone, what you lock stays as it is, and only you start a training.

> *"Add a sonar to the front of the body and connect it to the network."*<br>
> *"Why could this robot tip over?"*

<table>
<tr>
<td width="50%"><img src="docs/readme/ai-changes.webp" alt="Each tree that the agent placed is a row in Boron's AI Chat"></td>
<td width="50%"><img src="docs/readme/ai-connect.webp" alt="Connect AI with Claude, ChatGPT, Gemini, Grok and DeepSeek"></td>
</tr>
<tr>
<td valign="top"><b>Your AI app,</b> with the subscription you already have. Open <b>View > Connect Apps</b>, turn on <b>Let other apps control Boron</b> and copy the text shown there into your app. Works with any app that supports local <a href="https://modelcontextprotocol.io">MCP</a> servers.</td>
<td valign="top"><b>Your API key,</b> right inside Boron. Open <b>Ask AI</b>, click <b>Connect AI</b> and paste a key for Claude, ChatGPT, Gemini, Grok or DeepSeek. It is kept in the password storage of your system, never in a project.</td>
</tr>
</table>

Both are off until you turn them on. Other apps connect only on your own computer, never over the internet. What an AI reads about your project goes to the company behind it.

## Take it to real motors

Boron does not ask which motor you will buy. It simulates what a motor **does** and what a sensor **reports**, so the brain learns the machine, not a part number.

```mermaid
flowchart LR
    A[Your 3D model] --> B[Virtual motors<br>and sensors]
    B --> C[Trained brain]
    C --> D[Mid-layer]
    D --> E[Your real motors<br>and sensors]
```

An exported brain speaks in plain numbers: a power from -1 to 1, or a position in degrees or metres. A manifest lists every input and output by name, unit and order. The mid-layer translates them for your hardware, so another motor means another connection, not another brain.

> [!IMPORTANT]
> A brain that works in simulation still has to be tested on the real machine. Start with low power, hold the robot down and keep an emergency stop within reach.

## Five robots to start from

The rocket above and these four come with body, motors, sensors, network and rewards already set up, each on its own terrain. Pick one and train it.

<table>
<tr>
<td width="50%"><img src="docs/readme/starter-plane.webp" alt="RC plane in front of a field of tall poles in a mountain valley"></td>
<td width="50%"><img src="docs/readme/starter-rover.webp" alt="Rover measuring the distance to the walls of its maze"></td>
</tr>
<tr>
<td align="center"><b>RC Plane:</b> fly between tall poles to the goal, in the wind</td>
<td align="center"><b>Rover:</b> find the way through a maze among rocks</td>
</tr>
<tr>
<td><img src="docs/readme/starter-duck.webp" alt="Two-legged duck robot scanning the grass in front of it"></td>
<td><img src="docs/readme/starter-arm.webp" alt="Robot arm above a table with balls and a basket"></td>
</tr>
<tr>
<td align="center"><b>Walking Duck:</b> two legs, four kinds of ground in a meadow</td>
<td align="center"><b>Robot Arm:</b> pick up balls and put them in a basket</td>
</tr>
</table>

## Under the hood

| | | Why it matters |
| :--- | :--- | :--- |
| **Physics** | [MuJoCo](https://mujoco.org) 4.2 | The engine robotics researchers trust for joints, contacts and friction. Boron adds wind, gusts, lift and drag |
| **Core** | Native C++20 | Every robot is simulated in compiled code, spread over your CPU cores, with no Python in the physics loop |
| **Learning** | [PyTorch](https://pytorch.org), PPO | Standard tools and standard files. Boron can set up its own Python, or use yours |
| **3D view** | SDL3 GPU: Metal on macOS, Vulkan on Windows and Linux | Uses the graphics your computer already has |
| **AI agents** | [MCP](https://modelcontextprotocol.io) server in C++, and direct API access | Both use the same tools, so your AI app and the built-in chat can do the same work. No extra server to install |
| **Interface** | [Dear ImGui](https://github.com/ocornut/imgui) | Drawn on the GPU, with no browser inside. It ran at 120 frames per second in the pictures above |

Training runs as a separate program. If the studio closes or crashes, hours of learning are not lost.

## Build it

Boron is designed for **macOS, Windows and Linux**. You need CMake 3.24 or newer, a C++20 compiler and an internet connection for the first build, which downloads the libraries.

```bash
git clone https://github.com/Boron-Robotics/Boron.git
cd Boron
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 8
```

Then open `build/Boron.app` on macOS, `build\Release\boron_studio.exe` on Windows or `build/boron_studio` on Linux. On Linux, first install the packages listed in [build.yml](.github/workflows/build.yml). The first time you train, Boron helps you set up Python and PyTorch.

**Your first landing:** create a project, pick **Rocket Landing**, open **Train** and press **Start Training**.

## License

Boron is free software under the [GNU GPL, version 3 or later](LICENSE). **What you make with it is yours:** the license covers Boron, not your models, projects or trained brains.

Boron has a single maintainer and does not take pull requests. Bug reports and ideas are welcome as issues.

The starter models build on open designs: the arm on the KUKA LBR iiwa 14 from Drake and the Robotiq 2F-85 from ROS-Industrial (BSD), and the duck on Microduck from Pollen Robotics (Apache 2.0). Their license texts ship with Boron.
