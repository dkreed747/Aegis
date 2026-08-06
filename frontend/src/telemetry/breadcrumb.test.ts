import { BreadcrumbAccumulator } from '@/telemetry/breadcrumb';

const LAT = 42.218514;
const LON = -80.065171;
const DEG_PER_METER_LAT = 1 / 111132;

function latAtMetersNorth(meters: number): number {
  return LAT + meters * DEG_PER_METER_LAT;
}

describe('BreadcrumbAccumulator', () => {
  it('appends the first fix and sets the ENU origin', () => {
    // GIVEN: an empty accumulator
    const crumbs = new BreadcrumbAccumulator();
    expect(crumbs.origin()).toBeNull();

    // WHEN: the first fix arrives
    crumbs.push(LAT, LON, 1000);

    // THEN: one [lon, lat] point is stored and the origin is that fix
    expect(crumbs.positions()).toEqual([[LON, LAT]]);
    expect(crumbs.version()).toBe(1);
    expect(crumbs.origin()?.lat).toBe(LAT);
    expect(crumbs.origin()?.lon).toBe(LON);
  });

  it('gates appends on 0.5 m of movement', () => {
    // GIVEN: an accumulator with a first fix
    const crumbs = new BreadcrumbAccumulator();
    crumbs.push(LAT, LON, 0);

    // WHEN: a fix 0.3 m north arrives shortly after
    crumbs.push(latAtMetersNorth(0.3), LON, 100);

    // THEN: it is dropped
    expect(crumbs.positions()).toHaveLength(1);
    expect(crumbs.version()).toBe(1);

    // WHEN: a fix 0.6 m north of the last appended point arrives
    crumbs.push(latAtMetersNorth(0.6), LON, 200);

    // THEN: it is appended
    expect(crumbs.positions()).toHaveLength(2);
    expect(crumbs.version()).toBe(2);
  });

  it('appends a stationary fix once 2 s have elapsed', () => {
    // GIVEN: an accumulator with a first fix at t=0
    const crumbs = new BreadcrumbAccumulator();
    crumbs.push(LAT, LON, 0);

    // WHEN: stationary fixes arrive before the 2 s gate
    crumbs.push(LAT, LON, 1000);
    crumbs.push(LAT, LON, 1999);

    // THEN: they are dropped
    expect(crumbs.positions()).toHaveLength(1);

    // WHEN: a stationary fix arrives at t=2000
    crumbs.push(LAT, LON, 2000);

    // THEN: it is appended by the time gate
    expect(crumbs.positions()).toHaveLength(2);
  });

  it('caps the track at 5000 points dropping the oldest', () => {
    // GIVEN: an accumulator fed 5010 fixes each 1 m apart
    const crumbs = new BreadcrumbAccumulator();
    for (let i = 0; i < 5010; i += 1) {
      crumbs.push(latAtMetersNorth(i), LON, i * 100);
    }

    // WHEN: the cap is exceeded
    // THEN: only the newest 5000 remain and the oldest surviving point is fix #10
    expect(crumbs.positions()).toHaveLength(5000);
    expect(crumbs.positions()[0]?.[1]).toBeCloseTo(latAtMetersNorth(10), 9);
    expect(crumbs.positions()[4999]?.[1]).toBeCloseTo(latAtMetersNorth(5009), 9);
  });

  it('clears the track and origin on vehicle switch', () => {
    // GIVEN: an accumulator with points
    const crumbs = new BreadcrumbAccumulator();
    crumbs.push(LAT, LON, 0);
    crumbs.push(latAtMetersNorth(5), LON, 100);
    const versionBefore = crumbs.version();

    // WHEN: it is cleared
    crumbs.clear();

    // THEN: points and origin are gone and the version bumps so consumers repaint
    expect(crumbs.positions()).toHaveLength(0);
    expect(crumbs.origin()).toBeNull();
    expect(crumbs.version()).toBe(versionBefore + 1);

    // WHEN: a fix from the next vehicle arrives
    crumbs.push(30.0, -85.0, 200);

    // THEN: the origin is re-seeded from that fix
    expect(crumbs.origin()?.lat).toBe(30.0);
    expect(crumbs.positions()).toEqual([[-85.0, 30.0]]);
  });

  it('ignores null and non-finite fixes', () => {
    // GIVEN: an empty accumulator
    const crumbs = new BreadcrumbAccumulator();

    // WHEN: null/undefined/NaN fixes arrive
    crumbs.push(null, LON, 0);
    crumbs.push(LAT, null, 0);
    crumbs.push(undefined, undefined, 0);
    crumbs.push(Number.NaN, LON, 0);

    // THEN: nothing is appended and no origin is set
    expect(crumbs.positions()).toHaveLength(0);
    expect(crumbs.origin()).toBeNull();
    expect(crumbs.version()).toBe(0);
  });
});
