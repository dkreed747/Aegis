import { gridStepMeters } from '@/lib/gridStep';

function isLadderValue(step: number): boolean {
  const exponent = Math.floor(Math.log10(step) + 1e-9);
  const mantissa = step / 10 ** exponent;
  return [1, 2, 5].some((k) => Math.abs(mantissa - k) < 1e-9);
}

describe('gridStepMeters', () => {
  it('walks the 1-2-5 ladder as scale coarsens', () => {
    // GIVEN: meters-per-pixel values centered on each ladder step's ideal scale
    const ladder = [1, 2, 5, 10, 20, 50, 100, 200, 500, 1000];

    // WHEN: the step is chosen for a scale where that step spans ~118 px
    for (const step of ladder) {
      // THEN: the chooser picks exactly that ladder step
      expect(gridStepMeters(step / 118.32)).toBe(step);
    }
  });

  it('keeps grid spacing near the 100-140 px target band at any zoom', () => {
    // GIVEN: a sweep of scales from ~1 cm/px to ~100 km/px
    for (let exponent = -2; exponent <= 5; exponent += 0.1) {
      const metersPerPixel = 10 ** exponent;

      // WHEN: a step is chosen
      const step = gridStepMeters(metersPerPixel);
      const spacingPx = step / metersPerPixel;

      // THEN: it is a 1-2-5 value and the spacing stays within the ladder's reach of the band
      expect(isLadderValue(step)).toBe(true);
      expect(spacingPx).toBeGreaterThanOrEqual(74);
      expect(spacingPx).toBeLessThanOrEqual(190);
    }
  });

  it('never shrinks the step as the view zooms out', () => {
    // GIVEN: monotonically coarsening scales
    let previous = 0;
    for (let exponent = -2; exponent <= 5; exponent += 0.05) {
      // WHEN: steps are chosen in order
      const step = gridStepMeters(10 ** exponent);

      // THEN: each chosen step is >= the previous one
      expect(step).toBeGreaterThanOrEqual(previous);
      previous = step;
    }
  });

  it('falls back to 100 m for degenerate scales', () => {
    // GIVEN: zero, negative and non-finite meters-per-pixel
    // WHEN: the step is chosen
    // THEN: the 100 m fallback is returned
    expect(gridStepMeters(0)).toBe(100);
    expect(gridStepMeters(-4)).toBe(100);
    expect(gridStepMeters(Number.NaN)).toBe(100);
    expect(gridStepMeters(Number.POSITIVE_INFINITY)).toBe(100);
  });
});
