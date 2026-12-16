// This mapping is designed to give a set of 10 visually distinct levels.

import { RangeSensor } from "./state";
import { clamp } from "./util";

// Carried across from microbit_hal_display_set_pixel.
const brightMap = [0, 20, 40, 60, 80, 120, 160, 190, 220, 255];

export class Display {
  lightLevel: RangeSensor = new RangeSensor(
    "lightLevel",
    0,
    255,
    127,
    undefined,
  );
  private state: Array<Array<number>>;
  // Quarter turns, as passed to microbit_hal_display_rotate.
  private rotation: number = 0;
  constructor(private leds: SVGElement[]) {
    this.leds = leds;
    this.state = this.initialState();
  }

  initialState() {
    return [
      [0, 0, 0, 0, 0],
      [0, 0, 0, 0, 0],
      [0, 0, 0, 0, 0],
      [0, 0, 0, 0, 0],
      [0, 0, 0, 0, 0],
    ];
  }

  /**
   * This is only used for panic. HAL interactions are via setPixel.
   */
  show(image: Array<Array<number>>) {
    for (let y = 0; y < 5; ++y) {
      for (let x = 0; x < 5; ++x) {
        this.state[x][y] = clamp(image[y][x], 0, 9);
      }
    }
    this.render();
  }

  clear() {
    this.state = this.initialState();
    this.render();
  }

  setPixel(x: number, y: number, value: number) {
    value = clamp(value, 0, 9);
    this.state[x][y] = value;
    this.render();
  }

  getPixel(x: number, y: number) {
    return this.state[x][y];
  }

  /**
   * Pixel state stays unrotated; rotation only applies when rendering,
   * as in CODAL.
   */
  rotate(rotation: number) {
    this.rotation = rotation & 3;
    this.render();
  }

  render() {
    for (let x = 0; x < 5; ++x) {
      for (let y = 0; y < 5; ++y) {
        const value = this.renderValue(x, y);
        const led = this.leds[x * 5 + y];
        if (value) {
          const bright = brightMap[value];
          led.style.display = "inline";
          led.style.opacity = (bright / 255).toString();
        } else {
          led.style.display = "none";
        }
      }
    }
  }

  /**
   * Value shown at LED (x, y). Matches CODAL's NRF52LEDMatrix::render.
   */
  private renderValue(x: number, y: number) {
    switch (this.rotation) {
      case 1:
        return this.state[4 - y][x];
      case 2:
        return this.state[4 - x][4 - y];
      case 3:
        return this.state[y][4 - x];
      default:
        return this.state[x][y];
    }
  }

  boardStopped() {
    this.rotation = 0;
    this.clear();
  }
}
