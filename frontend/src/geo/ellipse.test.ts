import { ELLIPSE_SEGMENTS, tessellateEllipse } from '@/geo/ellipse';
import { makeEnuOrigin, toEnu } from '@/geo/enu';

const CENTER_LAT = 42.220114;
const CENTER_LON = -80.063071;

describe('tessellateEllipse', () => {
  it('closes the ring with segments + 1 points', () => {
    // GIVEN: the live keep-out ellipse parameters
    // WHEN: tessellated at the default segment count
    const ring = tessellateEllipse(CENTER_LAT, CENTER_LON, 45, 130, 60);

    // THEN: the ring has 65 points and the last equals the first
    expect(ring).toHaveLength(ELLIPSE_SEGMENTS + 1);
    expect(ring[ring.length - 1]).toEqual(ring[0]);
  });

  it('keeps every circle point within 1% of the radius', () => {
    // GIVEN: a degenerate ellipse (circle) of radius 100 m
    const radiusM = 100;
    const ring = tessellateEllipse(CENTER_LAT, CENTER_LON, 0, radiusM, radiusM);

    // WHEN: each vertex distance from the center is measured in the ENU frame
    const origin = makeEnuOrigin(CENTER_LAT, CENTER_LON);
    for (const point of ring) {
      const enu = toEnu(origin, point.lat, point.lon);
      const distance = Math.hypot(enu.e, enu.n);

      // THEN: the radius error is below 1%
      expect(Math.abs(distance - radiusM) / radiusM).toBeLessThan(0.01);
    }
  });

  it('aligns the semi-major axis with the requested compass bearing', () => {
    // GIVEN: an ellipse pointing 90 degrees (due east) with distinct axes
    const ring = tessellateEllipse(CENTER_LAT, CENTER_LON, 90, 130, 60);
    const origin = makeEnuOrigin(CENTER_LAT, CENTER_LON);

    // WHEN: the first vertex (theta = 0, on the major axis) is projected to ENU
    const first = ring[0];
    expect(first).toBeDefined();
    const enu = toEnu(origin, first?.lat ?? 0, first?.lon ?? 0);

    // THEN: it sits 130 m east of the center
    expect(enu.e).toBeCloseTo(130, 0);
    expect(Math.abs(enu.n)).toBeLessThan(1);

    // THEN: the quarter-turn vertex sits on the 60 m minor axis
    const quarter = ring[16];
    const quarterEnu = toEnu(origin, quarter?.lat ?? 0, quarter?.lon ?? 0);
    expect(Math.hypot(quarterEnu.e, quarterEnu.n)).toBeCloseTo(60, 0);
  });
});
