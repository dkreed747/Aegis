const LADDER = [1, 2, 5];
const TARGET_PX = Math.sqrt(100 * 140);
const FALLBACK_STEP_M = 100;

export function gridStepMeters(metersPerPixel: number): number {
  if (!Number.isFinite(metersPerPixel) || metersPerPixel <= 0) {
    return FALLBACK_STEP_M;
  }
  const idealM = metersPerPixel * TARGET_PX;
  const exponent = Math.floor(Math.log10(idealM));
  let best = 10 ** exponent;
  let bestError = Number.POSITIVE_INFINITY;
  for (const shift of [exponent - 1, exponent, exponent + 1]) {
    for (const mantissa of LADDER) {
      const step = mantissa * 10 ** shift;
      const error = Math.abs(Math.log(step / idealM));
      if (error < bestError) {
        bestError = error;
        best = step;
      }
    }
  }
  return best;
}
