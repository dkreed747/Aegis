import { laneRange } from '@/components/channels/laneScale';

describe('laneRange', () => {
  it('pads a normal series by 27% headroom on both sides', () => {
    // GIVEN: a data extent of 0..10
    // WHEN: the lane range is computed
    const [min, max] = laneRange(0, 10);

    // THEN: both edges gain 27% of the span
    expect(min).toBeCloseTo(-2.7, 10);
    expect(max).toBeCloseTo(12.7, 10);
  });

  it('pads a negative-span extent proportionally', () => {
    // GIVEN: a data extent of -8..-4 (span 4)
    // WHEN: the lane range is computed
    const [min, max] = laneRange(-8, -4);

    // THEN: each edge moves out by 1.08
    expect(min).toBeCloseTo(-9.08, 10);
    expect(max).toBeCloseTo(-2.92, 10);
  });

  it('pads a flat series by +/-0.5', () => {
    // GIVEN: every sample equals 7.61
    // WHEN: the lane range is computed
    // THEN: the range is centered with 0.5 padding
    expect(laneRange(7.61, 7.61)).toEqual([7.11, 8.11]);
  });

  it('falls back to a unit band when the extent is missing', () => {
    // GIVEN: an empty or all-gap series (uPlot passes null extents)
    // WHEN: the lane range is computed
    // THEN: a safe -0.5..0.5 band is returned
    expect(laneRange(null, null)).toEqual([-0.5, 0.5]);
    expect(laneRange(Number.NaN, 3)).toEqual([-0.5, 0.5]);
  });
});
