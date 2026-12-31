# Testpad: `Boron`

Tests done by looking and clicking in the real app. Run them before starting a bigger feature, or whenever the user asks. The automatic tests (`ctest`) check the parts; this checks that the product works for a person.

* **Quick round:** the tests marked **Q**, about the main path from a new project to an exported brain.
* **Full round:** everything.
* **One area:** for example only `Import limits`.

**Who:** `C` = Claude can do it with `--play` (below). `U` = the user has to do it, because it needs a visible window, the system's own windows or a judgment about how it feels.

**When a feature is added or changed,** add or change its test here in the same commit.

## Before you start
1. Build, and run the automatic tests: `cmake --build build -j` and `ctest --test-dir build -j8`.
2. **Never use the user's projects, settings or running Boron.** Work in a new empty folder, called `T` below.
3. Make the test models (about 3 s, 760 MB at most): `python3 tools/make_test_models.py T/models`.
4. For the disk space tests, use a small disk of about 300 MB, never the computer's own one. A small USB stick works everywhere. On macOS a disk image does too:
   ```bash
   hdiutil create -size 300m -fs APFS -volname BoronTest T/small.dmg
   ```
   ```bash
   hdiutil attach -nobrowse T/small.dmg
   ```

### Clicking without a visible window
```bash
BORON_CONFIG_DIR=T/config ./build/boron_studio --play < steps.txt
```
Boron then does one step per line and answers `ok` or `error` with the reason. All steps are listed in `studio/play.h`:
```
click 118 769          # places are in points, from the top left corner
drag 527 446 620 446
hold 480 420 1.5 Shift # keeps the button down, here with a key
type Test_Rover
key Ctrl+S             # Ctrl is Cmd on a Mac
pick T/models/good.stl # the answer to the next file or folder window
wait 2
shot T/picture.bmp     # look at it before clicking on
quit
```
* It only starts with `BORON_CONFIG_DIR` set. New projects then go into `T/config/projects`.
* Take a picture after every step that changes the screen, and look at it. Do not reuse places from an earlier run: they move when the window changes. On a Retina screen, halve the picture's pixels to get points. A click on the wrong place also answers `ok`, so only the picture tells whether it worked.
* To look between steps, keep it open with a named pipe instead of a file.

### Afterwards
* Stop every training you started, and only those.
* Take the test disk off (`hdiutil detach /Volumes/BoronTest`) and delete `T`.
* Fill in `Last runs` below. Write `not run` for what was skipped, never `passed`.

## 1. Projects
| # | Who | Do | Must happen |
| :--- | :--- | :--- | :--- |
| 1.1 Q | C | `+ New Project`, `Ground Rover Maze`, name it, check `Target:`, `Create Project` | The suggested name follows the template. Opens in Edit Mode with a rover in a walled maze, spawn point and goal |
| 1.6 | C | The same with `Rocket Landing`, `Walking Duck` and `Robot Arm` | A rocket above a round pad; a duck on flat ground beside bumps, a slope and steps; an arm in front of a table with four balls and a basket. All three are 3D models, and nothing sticks into anything else |
| 1.7 | C | `+ New Project`: click a starter, another one, and that one again; then `Create Project` | None is chosen at first. One at a time turns blue, the second click takes it back, and the suggested name follows. Without a starter: flat ground with a start and a goal, no robot |
| 1.2 Q | C | Move a wall, `Ctrl+S`, `File > Close Project`, open it again from `Recent Projects` | `File:` goes from `Unsaved changes` to `Saved`; the wall, the camera and the selection are as before |
| 1.3 | C | Change something, then close the project | Asks to save. `Cancel` stays, `Don't Save` leaves the file as it was |
| 1.4 | C | `File > Export .brn Package...`, then `Import .brn Package` on the Welcome screen | The imported project looks the same, models included |
| 1.5 | C | `Import Environment` and `Import Robot Rig` from another project | Only that half is replaced; one `Ctrl+Z` takes it back |
| 1.8 | C | Autosave every 30 s, change something, wait until the status bar says `copy from`, stop the test Boron by its process id, open the project again | `Unsaved Changes Found`; `Restore` brings the change back, `Discard` the saved state |

## 2. Hierarchy and Content Browser
| # | Who | Do | Must happen |
| :--- | :--- | :--- | :--- |
| 2.1 Q | C | Select a row, `Ctrl+D`, `F2` and a new name, `Delete`, then `Ctrl+Z` until all is back | Each action is one undo step, and nothing else changes |
| 2.2 | C | Ctrl-click and Shift-click rows, drag them into a `Container` | All go along, in order, and stay in the same place in the world |
| 2.3 | C | Hide a wall with the eye, open Preview | The wall is gone there too. Undo brings it back |
| 2.4 | C | Lock an object, click it in the 3D view | The click goes through it; the Hierarchy still selects it |
| 2.5 | C | Double-click a tile, then drag one into the 3D view | Added under the selected row; the dragged one lands where it was dropped |
| 2.6 | C | Drag an engine onto the `Environment` | Refused, with a tooltip that says why |
| 2.7 | C | Search in the Hierarchy and in the Content Browser, `Grid` / `List`, drag the top edge | Lists what matches; the height stays after reopening |
| 2.8 | C | Drag the right edge of the Hierarchy far to the right and far to the left, open Preview, double-click the edge | It stops at both ends, long names show in full when it is wide, Preview has the same width, the double-click brings back the usual one |
| 2.9 | C | Search `engine` from `Content`, then open `Checkpoints` of a trained project in `List` and `Grid` and hover a name | All engines are listed. The update number at the end of each name can be read, the tooltip has the full name |

## 3. 3D view, engines and sensors
| # | Who | Do | Must happen |
| :--- | :--- | :--- | :--- |
| 3.1 Q | C | Click an object, `W`, `E`, `R`, drag the handles, `F` | Moves, turns and scales it; the camera glides to it |
| 3.2 Q | C | Click the icon of a sensor | Selected in the Hierarchy too; its rays and range show |
| 3.3 | C | Drag a sensor's icon over the robot, then with a mirrored one | Sticks to the surface and points outward; the partner goes to the other side |
| 3.4 | C | `Point Along`, `Turn`, `Tilt`, `Put on Surface` | The line in the 3D view follows, or the air of a thruster |
| 3.5 | C | `Try It` on a hinge with limits | Moves only as far as the limits, and goes back after an edit |
| 3.6 | C | `Min Power` 0 and `Max Power` 50, drive it in Preview | Pushes only forward, half as strong |
| 3.7 | C | `Max Speed` on a wheel, full power in Preview | The robot stops getting faster at that speed |
| 3.8 | U | Orbit, pan, zoom and place parts by hand | Smooth, and nothing jumps |
| 3.9 Q | C | Add an `Object_Tracker` to the robot, choose a wall in `Follows`, open Preview and drive | A line goes to the wall; the Live panel shows its distance and direction, and both change |
| 3.10 | C | Add a `Depth_Grid`, `Columns` 16, `Rows` 12, open Preview in front of a wall or tree | Its frame shows in the 3D view; the Live panel shows a picture with the near things bright |
| 3.11 | C | A hinge with limits: `Brain Sets` `Angle` | `Min Power` and `Max Power` disappear, and a line explains it |
| 3.12 | C | Two engines: `Follows` the first, `Follows With` -100 %, open Preview, move the first | The second moves the other way, its own slider is grey, and the Blueprint counts one output |
| 3.13 | C | Select a `Goal Zone`, set `Reached By` to `Objects`, then back to `Robot` | `Max Tilt` is there only for the robot, and the line below explains it. `Reach`, `Lift` and `Each Object` are in the Reward Tuner only for objects |
| 3.14 | C | Turn `Fixed in Place` on for a robot in the air, open Preview | It stays there; off, it falls |
| 3.15 | C | `Rocket Landing`: click each side thruster and `Main_Engine`; then `Nose_Thruster` of `Aerial RC Flight` | Air blows out of the open end of its nozzle and moves, without an arrow. On the plane it flows back along the body |
| 3.26 Q | C | `B`, then every brush on the ground, `Raise` also with Shift; `Ctrl+Z` after each | The ring lies on the ground, and each does what the line below its settings says. One Undo takes back one stroke |
| 3.27 | C | `Stamp`: put down all five shapes, `Step` and `Ditch` also with `Turn` | The shape is where the outline was, with the size and height that were set |
| 3.28 | C | Raise the ground below a tree and below something that floats | The tree goes up with it, the other stays |
| 3.29 | C | `Map`: `Detail` 0.25 and `Apply Size`, then 0.05; save, close, open again | The shape stays. 0.05 is corrected with a line that explains it. The ground is the same after opening |
| 3.30 | C | Drive over a stamp and a ramp in Preview with the rover | The wheels follow the ground that is shown |
| 3.31 Q | C | `Terrains` folder: double-click all six, `Ctrl+Z` after each; then one with the buttons in the Inspector of `Terrain` | The ground gets its shape and colors, start, goal and walls stand on level ground, and one Undo brings the old ground back |
| 3.32 | C | New project from every starter, zoom out, then Preview | Plane in front of 18 tall poles in a mountain valley, rover yard among rocks, pad between dunes, duck lanes in a meadow, arm on a flat floor. Nothing is buried or floats |
| 3.33 | C | Tree or cylinder: `R`, drag the red handle to its middle until it is flat, let go, drag the red one out again, then the green one. The same with one side of a box | It opens again within one or two drags. A round shape stays round with either handle, and its outline fits it |
| 3.34 | C | New project `Aerial RC Flight`; then Preview with `Follow`, with a trained brain if there is one | It opens on the whole field: 18 poles, the plane at one end, the goal at the other. A pole that comes between the camera and the plane becomes see-through, the view never turns dark |
| 3.35 | C | `Aerial RC Flight`, `Environment`: `Wind` 10, 0, 0, `Gusts` 0, `Calm Near Ground` on. Open Preview with `Forces`, do nothing | The `Air` card shows less than 10 m/s, and less still as the plane sinks. Off, it stays at 10 |
| 3.36 Q | C | Add one sensor of each kind, look at `Works Like`, open `Errors` | None is `Perfect (Not Real)` or `Custom`. Changing an error shows `Custom` |
| 3.37 | C | Open a project from before 2026-12-30, select a sensor, `Make Realistic`, then `Ctrl+Z` | It says that its readings are perfect. The button adds errors and keeps `Max Range`, `Update Rate` and `Rays`; undo takes them back |
| 3.38 | C | Add an `Accelerometer`, let the robot stand in Preview, then select it | About 9.8 m/s2, nearly all of it `Up`, shaking a little |
| 3.39 | C | A wall in front of a `Sonar`: turn it by 45 degrees; then `Finish` `Glass` in front of an `Altimeter` that looks ahead | The sonar loses it; the laser looks through |
| 3.40 | C | Select a `Spawn Point`, `E`, drag the blue ring, then Preview. Type a `Rotation (deg)` for a `Goal Zone`, then `Ctrl+Z` | The box and its white arrow turn, and the robot starts in the direction of the arrow. The goal turns and goes back |
| 3.41 Q | C | Toolbox of the 3D view: point at every button, pick each tool, magnet on, another step, drag an object with and without `Ctrl`, `Terrain`, then fold it, open another project | Names and keys stand beside the buttons. The object moves in the chosen steps, with `Ctrl` freely. `Terrain` has no magnet. Folded, only the picked tool is left, also in the other project. The view behind it is blurred and all icons can be read, also over sand and snow |
| 3.42 | C | A new `Depth_Grid` in front of a flat wall, Preview. Then `Measure Straight Ahead` off | On: all cells that see the wall are equally bright. Off: the corners are darker |
| 3.43 Q | C | Select a sensor, click the question mark of `Kind`, then of another option. The same with an engine. Choose another kind at the top of the window, search, and open it with `Help > Sensors Help` and `Help > Engines Help` | The window opens at the top, then at the option, which is highlighted, with its value now and the default. The list at the top has only sensors or only engines, with space above the first and below the last. Nothing in the project changes |

### Every setting of motors and sensors
Do these with **every** starter: `Aerial RC Flight`, `Ground Rover Maze`, `Rocket Landing`, `Walking Duck` and `Robot Arm`. Click each motor and sensor in the Hierarchy and read its card in the Inspector. Write down every value that looks wrong, also when nothing is broken yet.

| # | Who | Do | Must happen |
| :--- | :--- | :--- | :--- |
| 3.16 Q | C | Select every motor, one after the other | `Moves` or `Pushes` names the right part. The limits make sense for that joint. `Lowest Angle` and `Highest Angle` are not both 0, unless it is a wheel (`Both the same: no limit`). No yellow warning |
| 3.17 Q | C | Look at the limits of every motor with `Brain Sets` `Angle` that the network controls, such as `Grip` | One is below 0 and the other above 0. With 0 at one end, half of what the network says does nothing, and it hardly learns to use that motor |
| 3.18 Q | C | `Try It` on every motor with limits, slowly from the lowest to the highest | The right part moves, around the right point and in the right direction, and stops at the limits. Nothing comes apart or goes through another part. Left and right do the same, mirrored |
| 3.19 | C | Motors with `Follows`: read `Follows With` and the limits of both, then move the first one in Preview | They move together the whole way. The limits fit: with -100 % they are the opposite ones, such as -15 to 6 and -6 to 15 |
| 3.20 | C | Change `Max Torque`, `Response Lag`, `Damping`, `Friction` and both limits of one motor, one at a time, each to a clearly different value. Look in Preview, then `Ctrl+Z` | Each makes a difference that fits its name: weaker, slower to react, slower to move, harder to move, stops elsewhere. Undo brings the old value back |
| 3.21 Q | C | Select every sensor | It sits on the right part and looks the right way. `Mounted On`, `Max Range`, `Blind Zone` and `Update Rate` make sense. A tracker has something in `Follows`, and does not say `Choose what it follows` |
| 3.22 | C | Change every setting of one sensor of each kind, one at a time, and look at the rays and the Live panel in Preview: `Max Range`, `Blind Zone`, `Rays`, field of view, `Noise Std`, `Dropout`, `Update Rate` | Each changes the rays or the reading as its name says. With `Noise Std` the value shakes, with `Dropout` it is lost now and then |
| 3.23 | C | Drag a slider to both ends, type a value that is too high, too low and one that is no number | It stops at its limits, and the slider, the number and the 3D view always agree |
| 3.24 | C | Change three values, save, close and open the project again | All three are still there, and nothing else changed |
| 3.25 Q | C | Look closely at every motor and sensor in the 3D view, also at the small parts | The markers do not hide the part they sit on, and none looks as if it pushed something |

## 4. Blueprint
| # | Who | Do | Must happen |
| :--- | :--- | :--- | :--- |
| 4.0 Q | C | Open the `Blueprint` of a new project from a starter | It is wired already, with no problems, and can be compiled |
| 4.1 Q | C | Delete the last `Linear` node. Drag from the dot at the right of the `State & Sensors` header to empty space, choose `Linear`, set `Outputs` to the number of engines, connect it to `Engine Outputs` | The problem count disappears |
| 4.2 | C | Set `Outputs` to another number | Red border and `!`; the Inspector says which number it needs. `Validate Graph` goes there |
| 4.3 Q | C | `Compile to PyTorch` | `The network works with PyTorch ...`, and the code is shown |
| 4.4 | C | Untick an engine in `Engine Outputs` | It gets `Fixed Power` and the size of the network's output changes |
| 4.5 | C | `Auto-Layout`, `Fit`, zoom, `Ctrl+Z` | Nodes line up; undo puts them back |

## 5. Preview
| # | Who | Do | Must happen |
| :--- | :--- | :--- | :--- |
| 5.1 Q | C | Open `Preview`, drag both motor sliders to 50 % | The robot stands on the ground, then drives without tipping over, until it hits a wall; score, sensors and speed change |
| 5.9 | C | `Rocket Landing`: open Preview, `Main_Engine` 60 % and `Side_Front` 100 %, then `Pause` | Air blows down out of the main nozzle and outward at the front, and the top tips to the back. It grows with the power, stops moving with `Pause` and is gone at 0 % |
| 5.10 | C | `Aerial RC Flight`: open Preview, full power, and fly or slide past the edge of the terrain | A little further out, or as soon as it falls below the ground, the robot is back at the start with every motor at 0, and a message says why. It can be driven again at once |
| 5.2 | C | `Pause`, `0.25x`, `Reset`, `Rays`, `Forces`, `Follow` | Each does what it says; `Reset` goes back to the start |
| 5.3 Q | C | Go `Train` → `Preview` → `Edit` → `Preview` | The ground is visible every time |
| 5.4 | C | `Aerial RC Flight`: thruster at full power, then move `Aileron_L`, `Elevator` and `Rudder` | It gets faster and the lift arrows grow; each flap goes to its angle and steers, and the right aileron goes the other way than the left one |
| 5.5 | C | Give a part no weight, open Preview | Stops and says which part; `Show in Edit Mode` goes there |
| 5.6 | C | `Rocket Landing`: open Preview, do nothing. `Reset`, then `Main_Engine` at 41 % | It falls, and the score says that it landed too fast. With power it falls no faster than at the start |
| 5.7 | C | `Walking Duck`: open Preview, then move `Hip_L`, `Knee_L`, `Ankle_L` and the same on the right a little | It stands by itself, the rays look at the ground in front of it, and the legs go to their angles |
| 5.8 | C | `Robot Arm`: open Preview, move the joints and `Grip` both ways | The arm holds itself, both fingers open and close together and stay upright, and the line of `Ball_Tracker` goes to the nearest ball |
| 5.11 | C | Name a motor and a sensor with about 30 letters and another motor with 60, open Preview, then select them in Edit Mode | The slider and the value stand below a name that does not fit; the longest ends in `...` and shows all of it on hovering. Short names stay on one line, and nothing overlaps |

## 6. Training
Use a new rover project; its blueprint is ready. 20 to 30 seconds are enough: this checks that it runs, not that it drives well.

| # | Who | Do | Must happen |
| :--- | :--- | :--- | :--- |
| 6.1 | C | Delete the wire to `Engine Outputs`, open `Train` | `The blueprint is not finished`, and `Start Training` is greyed out |
| 6.19 | C | Train a project for a moment and stop it, close it, delete its folder, make another kind of project with the same name, open `Train` | It is empty, as for any new project: no robots, no numbers, no `Go On` |
| 6.2 Q | C | `Start Training`, wait 15 s | Episodes, curves and `Last Checkpoint` go up; the robots move in their views |
| 6.3 Q | C | `Pause`, wait, `Resume` | The time and episodes stand still, then go on. Both buttons stay in place |
| 6.4 | C | `Robots on Screen` 1, 2, 4, 8, choose another robot, `Best Lately`, `Hold`, `4x` | The views change, the training does not |
| 6.20 | C | Train with `Wind` 3, `Gusts` 2 and `Wind Change` 2, `Robots on Screen` 8, then without any wind | Each view shows its own `Wind` and `Gust` below the name, and they change as it plays. `Hold` stops them. Nothing overlaps. Without wind there are none |
| 6.5 Q | C | While it trains: `File > Close Project`, then quit Boron and start it again | Still under `Trainings in the Background` with more episodes; `Watch` opens it |
| 6.6 Q | C | `Stop`, then `Go On` | Goes on from the last checkpoint, not from zero |
| 6.7 | C | Stop, change a mass, open `Train` | Lists the change; offers `Go On With Changes`, `Go On As Before` and `Start From Scratch` |
| 6.8 | C | Stop, add a sensor that the network reads, open `Train` | Says what does not fit; `Go On With Changes` is missing |
| 6.9 | C | Start trainings in two projects | Both are listed; the second one warns that they share the computer |
| 6.10 | U | Leave it for an hour or more on a scene that can be solved | The score rises, and the computer stays usable |

### Watching the parts closely
A rising score does not show that every part does its job. Use every starter, or at least the one that was changed. **Claude starts these trainings only when the user asks for them**; watching one that already runs is fine.

Show `Best Lately` in one view, double-click it to make it large, turn `Follow` on and get so close that single parts are clear. Take a picture every few seconds, or use `Hold`. Look after 1 minute, after 5 minutes and at the end.

| # | Who | Do | Must happen |
| :--- | :--- | :--- | :--- |
| 6.11 | C | Watch every moving part for at least three tries | Each one moves at some time, and its other way too. A part that never moves, or always stays at one end, is a finding: look at its limits (3.17) |
| 6.12 | C | Watch where parts meet: fingers, links, knees, wheels, flaps | Nothing comes apart, shakes, or goes through another part, the ground or an object. Mirrored parts and followers stay together |
| 6.13 | C | Watch what the robot touches, with `Hold` at the moment something else moves | An object moves only when a drawn part touches it, not before and not later |
| 6.14 | C | Watch what each sensor follows or sees | Trackers point at the right thing and change when it is done. Rays end at what is there |
| 6.15 | C | Compare what it does with what it should do, not only with the score | It does more of the task as time goes on. If the score rises but it only waits or hovers, that is a finding: write down which part it does not use |
| 6.16 | C | Look at how the tries end, and at `Reached the Goal` and `Trying Things Out` in the curves | Not all tries end in the same way after a few minutes. A goal that stays at 0 % while `Trying Things Out` gets small means that it is stuck |
| 6.18 | C | `Rocket Landing` or `Aerial RC Flight`: watch the thrusters, with `Hold` and with the bar at the bottom | Air blows out as in Preview, more with more power. It stands still with `Hold`. Recordings from before 2026-12-28 have none |
| 6.17 | C | Afterwards: the newest brain in Preview (7.1), and watch the value of every motor in the Live panel | Every motor is used over a good part of its range, and the part follows it |

What to look for in each starter:

| Starter | Parts and movements |
| :--- | :--- |
| `Aerial RC Flight` | Both ailerons go opposite ways; elevator and rudder move; the nose follows them |
| `Ground Rover Maze` | Both wheels turn and grip, also apart from each other; it turns at walls and does not tip over |
| `Rocket Landing` | The nozzle tilts both ways, all four side thrusters blow outward, and it lands on its feet |
| `Walking Duck` | All ten leg motors move, both feet leave the ground in turn, the head stays still and nothing drags |
| `Robot Arm` | The hand goes down to a ball and not only above it, the fingers open and close and stay upright, hold the ball, lift it and let go over the basket. `Ball_Tracker` then changes to the next ball |

## 7. The trained brain
| # | Who | Do | Must happen |
| :--- | :--- | :--- | :--- |
| 7.1 Q | C | Preview, `Who Drives`: `Brain` | It drives by itself; the motor sliders move and cannot be dragged |
| 7.2 | C | `Start Test` | 100 episodes, then how often it reached the goal and how the others ended |
| 7.3 | C | Delete one wheel engine and add another, choose `Brain` again | Says that it does not fit; `Connect Brain` opens and connects it |
| 7.4 Q | C | `File > Export Brain...`, `Export Brain` | `PyTorch` is `Checked`, `ONNX` is `Checked` or `Not checked`; the folder has the files |

## 8. Import limits
With the files from `tools/make_test_models.py`, using `+ Import...`. To see the warnings, double-click the imported tile.

| # | Who | File | Must happen |
| :--- | :--- | :--- | :--- |
| 8.1 Q | C | `good.stl` | Imported and added without a warning |
| 8.2 | C | `too_large.glb` | Refused: 501 MB, at most 500 MB. Nothing is copied into the project |
| 8.3 Q | C | `too_many_triangles.stl` | Refused: 5,000,001 triangles, at most 5,000,000 |
| 8.4 | C | `many_triangles.stl` | Warns: 1,200,000 triangles. `Add` still works |
| 8.5 | C | `many_pieces.obj`, tick `Keep pieces separate` | Warns: 250 pieces. `Join Into One` unticks it and the warning goes |
| 8.6 | C | `tiny.stl` | Warns that it is 2 mm large. Gone after choosing `Metres` |
| 8.7 | C | `large_picture.obj` | Says that the picture is shown smaller; the file itself stays 5000 px |

## 9. Disk space check
With a project on the small test disk. Fill the disk with a file (`dd if=/dev/zero of=/Volumes/BoronTest/filler bs=1m count=...`), and delete that file to free it again.

| # | Who | Free | Do | Must happen |
| :--- | :--- | :--- | :--- | :--- |
| 9.1 Q | C | About 250 MB | Import `good.stl` | Works, and says how little is free |
| 9.2 Q | C | Nothing | Change something, `Ctrl+S` | Says that the disk is full. `Unsaved changes` stays, `project.json` is untouched, no `.tmp` file is left. After freeing space, `Ctrl+S` works |
| 9.3 | C | Less than needed | Export a `.brn` of a project with a large model | `It needs ..., but only ... is free`, and no file is left |
| 9.4 | C | Less than needed | Import that `.brn` onto the disk | Refused before anything is unpacked |
| 9.5 | C | Below 200 MB | Open `Train` | Refused: `Free some before training` |
| 9.6 | C | 200 MB to 2 GB | Open `Train`, then `Export Brain` | Both warn, and both work |

## 10. Look and feel
| # | Who | Do | Must happen |
| :--- | :--- | :--- | :--- |
| 10.1 | C | Pictures of every screen at 1280 × 800 and 1920 × 1080 | No cut-off or overlapping text |
| 10.2 | C | Compare with `docs/design/boron_product_ui.html` | The same, apart from the known differences in `ai/UI_UX_SPEC.md` |
| 10.3 | C | Press `Esc` in a dialog, also with a list open or a field being edited | Closes the list or ends the editing first, then the dialog |
| 10.4 | U | The system's own windows: open a folder, pick a file, drop a file on the window | They open, and the choice arrives |

## 11. AI chat
Needs an API key. Only the user enters keys: Claude never types one and never asks a real provider. For its own rounds it uses a pretend provider on this computer (`BORON_AI_TEST_ADDRESS`). What starts with `/` works without an AI.

| # | Who | Do | Must happen |
| :--- | :--- | :--- | :--- |
| 11.1 Q | C | Click the line below the 3D view, type a question of several lines (`Shift+Enter`), send it with `Enter`, `Undo` a change in the answer | Opens beside the Content Browser as a tab, ready to type. The text wraps and the field grows. It says what the AI is doing, with `Stop`, then an answer; the row says `Undone` |
| 11.2 | C | `Bottom`, `Side` and `Full`, each in 3D Viewport, NN Blueprint, Preview and Train; also in the smallest window | The conversation stays. Nothing overlaps; in the smallest window `Side` covers the Inspector. Hint and `AI sees` follow the screen. Another screen ends `Full` |
| 11.3 | C | Drag its edge at the bottom and at the side, hide it, close Boron and open the project again | Place and sizes are as before, the Content Browser too |
| 11.4 | C | Select a part, write something, press `Esc`, then `Delete`; `Cmd/Ctrl+L` twice | The part stays, and so does the text |
| 11.5 | U | Use it for a while on the side and at the bottom | Easy to read and to reach, never in the way |
| 11.6 Q | C | Type `/help`, then `/scene.add kind=piston on=Body` and `/settings.set item=Main_Engine name="Max Force" value=500` in the rocket project | The list of tools. The piston shows in the Hierarchy and the 3D view, the force in the Inspector. Each answer is a row with `Undo`; only the newest can be clicked |
| 11.7 | C | `Undo` and `Redo` in the row, `Cmd/Ctrl+Z`, then change something by hand | The row follows the keys. After the change by hand its button is off |
| 11.8 | C | A wrong name, a value outside the limits, a locked part | The answer says what is possible. Nothing changes |
| 11.9 | C | `/network.read`, `/network.add_node kind=ReLU` in the NN Blueprint | The nodes with their wires. The new node stands beside the others |
| 11.10 | U | Send a change while a training runs | It is only `Suggested`, and `Apply` puts it into the project |
| 11.11 Q | C | Without an AI: send a question, paste a wrong key, then a right one, close the window | The window opens and the question stays. The wrong key is refused in plain words. Then `Answers now`, the model and the last 4 characters; the chat names the model |
| 11.15 | C | Click the copy button beside a question and the one below an answer, and paste into the prompt | The icon turns green, `Copied` shows for a moment, and the whole text is there, with the changes |
| 11.16 Q | C | `Connect Apps`, turn the switch on. With a pretend app that starts `boron_mcp`: read, add a part, move it. Then turn the switch off | The green chip names the app. Each change is a row below `From ...`, and only the newest `Undo` can be clicked. After switching off the app is told what to turn on |
| 11.17 | C | The same with Boron hidden, with two of them open, on the Welcome screen, and closed | Hidden it answers just as fast. Otherwise it says what to do: close one, open a project, open Boron |
| 11.18 | U | Add Boron to Antigravity, Claude and any other app that supports MCP with the text from `Connect Apps`. In the rocket project ask: `What is selected in Boron?`, `Add 2 more spawn points around the first one`, `Is anything floating?` | It answers about the open project. The spawn points show at once, and each has its row with `Undo`. Each app counts for itself |
| 11.19 | U | Ask the app for a change while a training runs | It is refused with the reason, and the training goes on |
| 11.20 Q | C | Type `/help.read`, `/help.read about="Depth Grid"`, then `/help.read about=Sonar option="Sees Objects"`. With a pretend app that starts `boron_mcp`: call `help_read` | All sensors and engines in a line each, the whole page, then only `GeomGroup Mask`. The app gets the same texts. Nothing in the project changes |
| 11.12 | U | Connect each provider with your own key. Ask all of them the same in the rocket project: `What is this robot?`, `Is anything missing?`, `Make the main engine 10 % stronger`, `Add an altimeter to the body and connect it to the network`, `Why could it tip over?` | Every answer fits the project. The two changes are right, each is one `Undo`. Claude, Gemini, ChatGPT, Grok and DeepSeek each count for themselves |
| 11.13 | U | Close Boron and open it again, ask something, then `Disconnect` | It is still connected. The Keychain may ask once for permission, also after a new build. After `Disconnect` there is no `Boron` entry for that provider in Keychain Access |
| 11.14 | U | Turn the internet off and ask; ask something long and press `Stop` | It says that the company cannot be reached. `Stop` ends it at once, and nothing changed |

## When something looks wrong
Write down the starter, the part, the setting with its value, what happened and what should have happened, with a picture. A test with a finding did not pass, even if nothing crashed.

## Known and left as they are
* Rover projects made before 2026-12-26 keep their strong motors (`Max Torque` 12) and can tip over. New ones have 1.5.

## Last runs
Newest first. Keep the last ten.

| Date | System | Round | Result |
| :--- | :--- | :--- | :--- |
| 2026-12-31 | macOS 27 | 11.20 | Passed with the plane: a pretend app read all three through `boron_mcp`, and the page of the Depth Grid was opened in the AI Chat |
| 2026-12-31 | macOS 27 | 3.43 | Passed, in part, with a Depth Grid and a hinge on the plane. The lists of sensors and of engines were opened from the `Help` menu; searching was not tried in the app. 3.42 was not run; automatic tests cover it |
| 2026-12-31 | macOS 27 | 3.41 | Passed, in part, with the plane, over mountains, grass and sand: tools, tooltips, steps of 1 m (a pole went up exactly 4 m), `Terrain` and folding. Dragging with `Ctrl`, `Rotate` and `Scale` in steps and a second project were not tried in the app; `Ctrl` and remembering are covered by automatic tests |
| 2026-12-31 | macOS 27 | 3.40 | Passed with the plane |
| 2026-12-31 | macOS 27 | 5.11 | Passed, in part, with the plane in Preview, the Inspector and `Project Settings`. The tooltip was not hovered |
| 2026-12-30 | macOS 27 | 6.20 | Passed, in part, with the plane and engines that only wander (nothing learned): 4 and 8 views, each with its own wind and gust, and no pill without wind. `Hold` was not clicked |
| 2026-12-30 | macOS 27 | 6.19 | Passed, in part: with a copy of a real old rover training at the place of a new plane project. `Train` showed the rover before the fix and is empty after it. The project was not deleted and made by clicking |
| 2026-12-30 | macOS 27 | 3.36 to 3.38 | Passed, in part, with the plane: the ray fan, its `Errors`, the orange note of a sensor from before, and an `Accelerometer` in Preview while flying. `Make Realistic` was seen, not clicked, and the robot did not stand. 3.39 not clicked (covered by automatic tests) |
| 2026-12-30 | macOS 27 | 3.35 | Passed, in part: about 2 m/s of 10 at the plane on the ground. Without `Calm Near Ground` it was not tried in the app (covered by automatic tests) |
| 2026-12-30 | macOS 27 | 5.10 | Passed, in part: the plane slid over the edge and was back at the start, motors at 0, with the message. Getting too far away in the air was not reached in the app (covered by automatic tests) |
