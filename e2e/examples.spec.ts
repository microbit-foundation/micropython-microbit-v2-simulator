import * as fs from "node:fs";
import * as path from "node:path";
import { expect, Simulator, test } from "./fixtures";

const examplesDir = path.join(__dirname, "..", "src", "examples");

interface ExampleSpec {
  /**
   * Checks while the example runs. Examples without one run for a short
   * while and only need to avoid errors.
   */
  check?: (simulator: Simulator) => Promise<void>;
  /** Most examples loop forever. These reach the REPL prompt. */
  finishes?: boolean;
  /** The example deliberately ends with an uncaught exception. */
  raises?: boolean;
  timeout?: number;
}

const specs: Record<string, ExampleSpec> = {
  accelerometer: {
    check: async (sim) => {
      await sim.setValue("gesture", "shake");
      await sim.expectSerial(/shake/);
    },
  },
  audio: {
    check: (sim) => sim.expectSerial(/play tone at frequency 976/),
  },
  background: {
    finishes: true,
    check: (sim) => sim.expectSerial(/This should be printed/),
  },
  buttons: {
    finishes: true,
    check: async (sim) => {
      await sim.setValue("buttonA", 1);
      await sim.expectSerial(/A\n0\n/);
    },
  },
  clap: {
    check: async (sim) => {
      await sim.clap();
      await sim.expectSerial(/clap\n/);
    },
  },
  compass: {
    check: async (sim) => {
      await sim.setValue("compassHeading", 90);
      await sim.expectSerial(/heading: {2}90/);
    },
  },
  data_logging: {
    check: async (sim) => {
      await sim.waitForMessage("log_output");
    },
  },
  display: { finishes: true, timeout: 30_000 },
  display_rotate: {
    check: async (sim) => {
      await sim.setValue("buttonA", 1);
      await sim.setValue("buttonA", 0);
      // ARROW_NW turned a quarter anticlockwise (ARROW_SW), as CODAL does,
      // with get_pixel() still unrotated.
      await sim.expectDisplay("00009:00090:90900:99000:99900");
      await sim.expectSerial(/rotation 90 top left pixel 9\n/);
    },
  },
  inline_assembler: {
    raises: true,
    check: async (sim) => {
      await sim.setValue("buttonA", 1);
      await sim.setValue("buttonA", 0);
      await sim.expectSerial(/^3\n/);
      await sim.setValue("buttonB", 1);
      await sim.setValue("buttonB", 0);
      await sim.expectSerial(
        /NotImplementedError: simulator limitation: asm_thumb code/,
      );
      await sim.skipErrorScroll();
    },
  },
  microphone: {
    check: async (sim) => {
      await sim.setValue("soundLevel", 123);
      await sim.expectSerial(/\n123\n/);
    },
  },
  music: { finishes: true },
  pin_touches: {
    finishes: true,
    check: async (sim) => {
      for (let i = 0; i < 2; i++) {
        await sim.setValue("pin0", 1);
        await sim.setValue("pin0", 0);
      }
      await sim.setValue("buttonA", 1);
      await sim.expectSerial(/pin 0 was touched 2 time\(s\)\n/);
    },
  },
  pin_logo: {
    check: async (sim) => {
      await sim.setValue("pinLogo", 1);
      await sim.expectSerial(/touched\n/);
      await sim.setValue("pinLogo", 0);
      await sim.expectSerial(/touched\nreleased\n/);
    },
  },
  radio: {
    check: async (sim) => {
      await sim.waitForState((s) => (s.radio as any)?.enabled === true);
      await sim.radioInput(new TextEncoder().encode("hello"));
      await sim.expectSerial(/b'hello'/);
    },
  },
  random: {
    // machine.reset() at the end runs the program again.
    check: (sim) =>
      sim.expectSerial(/Fixed seed {2}(\d+)\n[\s\S]*Fixed seed {2}\1\n/, {
        timeout: 15_000,
      }),
  },
  sensors: {
    check: async (sim) => {
      await sim.setValue("lightLevel", 200);
      await sim.expectSerial(/\n200\n/);
    },
  },
  sound_effects_builtin: { finishes: true },
  sound_effects_user: { finishes: true },
  sound_level_db: {
    check: async (sim) => {
      await sim.setValue("soundLevel", 255);
      await sim.expectSerial(/\n255 100\.0\n/);
      // 52 + 128 * 48 / 255, checking the mapping between the ends.
      await sim.setValue("soundLevel", 128);
      await sim.expectSerial(/\n128 76\.09\d*\n/);
    },
  },
  speech: { finishes: true },
  stack_size: {
    finishes: true,
    check: (sim) => sim.expectSerial("maximum recursion depth g(): 126"),
  },
  volume: {
    check: async (sim) => {
      await sim.setValue("lightLevel", 100);
      await sim.expectSerial(/volume 100\n/);
    },
  },
};

const examples = fs
  .readdirSync(examplesDir)
  .filter((f) => f.endsWith(".py"))
  .map((f) => path.basename(f, ".py"));

test("every example has a spec", () => {
  expect(Object.keys(specs).sort()).toEqual(examples.sort());
});

for (const name of examples) {
  const spec = specs[name] ?? {};
  test(`example ${name}`, async ({ simulator }) => {
    const timeout = spec.timeout ?? 15_000;
    test.setTimeout(timeout + 10_000);
    await simulator.run(
      fs.readFileSync(path.join(examplesDir, `${name}.py`), "utf-8"),
    );
    await spec.check?.(simulator);
    if (spec.finishes) {
      await simulator.expectFinished({ timeout });
    } else if (!spec.check) {
      await simulator.page.waitForTimeout(2_000);
    }
    if (!spec.raises) {
      // Errors in the user's program are printed as a traceback.
      expect(await simulator.serial()).not.toMatch(/Traceback/);
    }
  });
}
