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

[Draw its brain](#draw-its-brain) · [AI agents](#work-side-by-side-with-your-ai-agent) · [How it works](#how-it-works) · [Terrains](#give-it-a-world-to-learn-in) · [Motor agnostic](#motor-agnostic-by-design) · [Under the hood](#under-the-hood) · [Build it](#build-it)

<img src="docs/readme/rocket-landing.webp" width="100%" alt="A rocket falls towards a landing pad between sand dunes, brakes and lands upright, driven by a trained neural network">

</div>

### Nobody programmed this landing. It was learned.

A neural network trained in Boron flies all seven motors, and the panel on the right shows every move it makes.<br>
<sub>A real recording of the trained brain. Only the color of the flame, the glow and the frame were added.</sub>

| **5 minutes** | **92 of 100** | **301×** |
| :---: | :---: | :---: |
| of training on a MacBook Pro (M2 Pro) | test flights landed upright on the pad | faster than real time while training, 10 rockets together |

## Draw its brain

Sensors on the left, motors on the right. What happens in between is yours to draw.

<img src="docs/readme/draw-the-brain.webp" width="100%" alt="A neural network as connected blocks: camera, goal, body and joint readings each go through their own branch, join, pass a memory and a reflex path, and end in six leg motors">

An example for a walking robot. Its camera, goal, balance and joints each get their own branch, then a memory and a reflex path decide together what six leg motors do.

- **Every sensor is already there.** Add one to the robot and it shows up as an input, ready to connect.
- **Mistakes show up while you draw.** Each block shows how many numbers go in and come out, and Boron tells you when two don't fit.
- **It becomes real PyTorch.** One click turns the drawing into code you can read, keep and learn from.

## Work side by side with your AI agent

Say what you want in the AI app you already use. It works on the project that is open in Boron, and you watch it happen.

<img src="docs/readme/ai-agent.webp" width="100%" alt="Antigravity is asked for taller and more trees between the spawn points and the destination, and 14 trees stand in the open Boron project">

One request, four minutes, 14 trees. The agent measured the ground, set every trunk into the slope and kept the starts and the goal clear.

- **It measures instead of guessing.** Boron gives it numbers, not screenshots: sizes, distances, the slope of the ground, what a sensor sees, what floats or is stuck.
- **It knows the whole robot.** It can place parts, motors and sensors, wire the neural network, tune settings and rewards, and read how the last training went.
- **You keep control.** Every change shows up at once and can be undone, what you lock stays as it is, and only you start a training.

Things to ask:

> *"Add a sonar to the front of the body and connect it to the network."*<br>
> *"Why could this robot tip over?"*<br>
> *"Is anything floating or stuck?"*

### Two ways to connect

<table>
<tr>
<td width="50%"><img src="docs/readme/ai-changes.webp" alt="Each tree that the agent placed is a row in Boron's AI Chat"></td>
<td width="50%"><img src="docs/readme/ai-connect.webp" alt="Connect AI with Claude, ChatGPT, Gemini, Grok and DeepSeek"></td>
</tr>
<tr>
<td align="center"><b>Your AI app.</b> Uses the subscription you already have. Its changes are listed in Boron.</td>
<td align="center"><b>Your API key.</b> Ask right inside Boron: Claude, ChatGPT, Gemini, Grok or DeepSeek.</td>
</tr>
</table>

**With your AI app:** open **View > Connect Apps**, turn on **Let other apps control Boron** and copy the text shown there into the MCP settings of your app. It works with any app that supports local [MCP](https://modelcontextprotocol.io) servers.

**With an API key:** open **Ask AI**, click **Connect AI** and paste your key. It is kept in the password storage of your system, never in a project.

Both are off until you turn them on. Other apps connect only on your own computer, never over the internet. What an AI reads about your project goes to the company behind it.

## From a 3D model to a trained brain

<table>
<tr>
<td width="50%"><img src="docs/readme/editor.webp" alt="The rocket in the 3D editor with its motors and sensor"></td>
<td width="50%"><img src="docs/readme/blueprint.webp" alt="The rocket's neural network as connected blocks"></td>
</tr>
<tr>
<td align="center"><b>Build the body.</b> Put motors and sensors right on your model.</td>
<td align="center"><b>Start small.</b> This is the whole network that lands the rocket.</td>
</tr>
</table>

### How it works

1. **Import** your model: `.glb`, `.gltf`, `.obj` or `.stl`.
2. **Choose its world.** Pick a ready-made terrain or shape your own, then add obstacles, starts and goals.
3. **Add motors and sensors.** Thrusters, hinges and pistons, with ray fans, sonar, radar, altimeters, depth grids and object trackers.
4. **Draw the network.** Connect what the robot senses to what its motors do, block by block. Boron turns the drawing into PyTorch code you can read.
5. **Choose what counts as success.** Reward progress, a soft landing or a steady walk with simple numbers, without writing reward code.
6. **Train.** Many copies practice at once, in the background. Close the studio and the training keeps going.
7. **Export the brain** as PyTorch and ONNX files that run without Boron.

<img src="docs/readme/training.webp" width="100%" alt="Eight rockets coming down on their pads side by side, with the score and success rate climbing during training">

<div align="center"><i>Watch up to 8 robots side by side while the curves show whether they are really learning.</i></div>

## Give it a world to learn in

A robot that has only seen a flat floor has only learned a flat floor. Double-click a terrain and the ground is there, then shape it with brushes, as in a game engine.

<img src="docs/readme/terrains.webp" width="100%" alt="The ground under a maze changes from rocks to desert, moon, mountains and meadow, then a brush raises two hills">

- **Six ready-made terrains:** Flat, Meadow, Desert, Rocky, Mountains and Moon.
- **Six brushes:** Raise, Smooth, Flatten, Roughen, Ramp and Stamp, which puts down hills, rocks, steps, ditches and craters in exact sizes.
- **Your scene stays in place.** Starts, goals and walls get level ground, and trees go up and down with the hills.
- **It is real ground, not a backdrop.** Wheels, feet and distance sensors meet the same surface you see.

## Motor agnostic by design

Boron does not ask which motor you will buy. It simulates what a motor **does** (force, turning, limits, delay) and what a sensor **reports**. The brain learns the machine, not a part number.

```mermaid
flowchart LR
    A[Your 3D model] --> B[Virtual motors<br>and sensors]
    B --> C[Trained brain]
    C --> D[Mid-layer]
    D --> E[Your real motors<br>and sensors]
```

An exported brain speaks in plain numbers. Each motor gets a power from -1 to 1 or a position in degrees or metres, and a manifest lists every input and output by name, unit and order. The mid-layer translates those numbers for your hardware, so choosing another motor means changing the connection, not redrawing the brain.

> [!IMPORTANT]
> A brain that works in simulation still has to be tested on the real machine. Start with low power, hold the robot down and keep an emergency stop within reach.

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

## Five robots to start from

The rocket above and these four come ready to train, each on its own terrain, with body, motors, sensors, network and rewards already set up.

<table>
<tr>
<td width="50%"><img src="docs/readme/starter-plane.webp" alt="RC plane flying towards snow-topped mountains"></td>
<td width="50%"><img src="docs/readme/starter-rover.webp" alt="Rover scanning the walls of a maze among rocks"></td>
</tr>
<tr>
<td align="center"><b>RC Plane:</b> fly through a mountain valley, in the wind</td>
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
