# DownDraft

![Gameplay](gameplay.gif)

## Screenshots

![Front Screen](frontscreen.png)
![In-Game](ingame.png)

DownDraft is an action-packed game for the [Arduboy](https://arduboy.com/) handheld console. In this game, players navigate a falling character through various hazards and platforms, aiming to survive and achieve the highest score.

## Game Features

- **Dynamic Gameplay:** Navigate through falling platforms and avoid dangerous hazards.
- **Multiple Stages:** Experience different phases with increasing difficulty and unique musical themes.
- **Power-Ups:** Collect various power-ups to enhance your abilities:
  - **Energy Boost:** Increases maximum energy and refills current energy.
  - **Extra Life:** Grants an additional life for survival.
  - **Slowdown:** Temporarily slows down the game speed for better control.
  - **Barrier:** Provides a protective shield against hazards.
- **Score Tracking:** High scores are saved to the EEPROM, allowing you to compete against your own best performances.

## Controls

- **Left / Right Buttons:** Move the player horizontally.
- **A Button:** Jump (consumes energy).
- **B Button:** Plummet / Smash through soft platforms and enemies (consumes energy).
- **Menu Navigation:** Use the directional buttons and A/B buttons to navigate and select options in the menu.

## How to Play

1. **Survive:** Keep your character on the platforms as they move upwards. Falling off the bottom or getting hit by hazards will cost you a life.
2. **Collect Power-Ups:** Grab power-ups to help you survive longer and score more points.
3. **Manage Energy:** Jumping and plummeting consume energy. Be sure to land on platforms to recharge or collect energy power-ups.
4. **Smash Enemies:** Use the plummet move (B Button) to stomp on enemies for extra points and safety.

## Development

This game was developed using [cloud.arduboy.com](https://cloud.arduboy.com/), an online platform for coding, compiling, packaging, and editing images for the Arduboy.

![Coding in the Cloud](downdraft-cloud-coding.png)
![Image Editing in the Cloud](downdraft-cloud-image.png)

## Installation

To play DownDraft on your Arduboy:

1. Ensure you have the [Arduino IDE](https://www.arduino.cc/en/software) installed.
2. Install the `Arduboy2` and `ArduboyTones` libraries via the Library Manager.
3. Download the source code from this repository.
4. Open `Sketch.ino` in the Arduino IDE.
5. Connect your Arduboy to your computer.
6. Select the correct board and port in the Arduino IDE.
7. Click the **Upload** button to flash the game onto your Arduboy.

Alternatively, you can flash the provided `downdraft.hex` file using the [Arduboy Hueman](https://github.com/MrBlinky/Arduboy-Python-Utilities) or other compatible flash tools.

## License

This project is licensed under the MIT License. See the [LICENSE](LICENSE) file for details.

## Credits

- Developed by Tony
- Powered by the Arduboy2 and ArduboyTones libraries.
