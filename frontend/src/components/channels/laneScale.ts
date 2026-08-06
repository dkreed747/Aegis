export const LANE_HEADROOM_RATIO = 0.27;
export const LANE_FLAT_PAD = 0.5;

export function laneRange(
  dataMin: number | null | undefined,
  dataMax: number | null | undefined,
): [number, number] {
  if (
    dataMin == null ||
    dataMax == null ||
    !Number.isFinite(dataMin) ||
    !Number.isFinite(dataMax)
  ) {
    return [-LANE_FLAT_PAD, LANE_FLAT_PAD];
  }
  if (dataMin === dataMax) {
    return [dataMin - LANE_FLAT_PAD, dataMax + LANE_FLAT_PAD];
  }
  const pad = (dataMax - dataMin) * LANE_HEADROOM_RATIO;
  return [dataMin - pad, dataMax + pad];
}
