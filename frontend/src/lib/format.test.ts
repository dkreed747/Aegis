import {
  fmtAge,
  fmtAngle2,
  fmtChannelValue,
  fmtClockZ,
  fmtCoord,
  fmtElapsed,
  fmtElevation,
  fmtEtaZ,
  fmtHeading,
  fmtMeters1,
  fmtSpeed,
  fmtWaypointPos,
} from '@/lib/format';
import type { Elevation } from '@/lib/format';

describe('fmtAge', () => {
  it.each<[number | null | undefined, string]>([
    [null, '—'],
    [undefined, '—'],
    [-0.5, '—'],
    [0, '0.00 s'],
    [0.041, '0.04 s'],
    [0.955, '0.95 s'],
    [1, '1.0 s'],
    [1.26, '1.3 s'],
    [12.34, '12.3 s'],
  ])('formats %s as %s', (input, expected) => {
    // GIVEN: an age in seconds (or absent)
    // WHEN: formatted
    // THEN: <1 s gets 2 decimals, >=1 s gets 1 decimal, absent/negative is an em dash
    expect(fmtAge(input)).toBe(expected);
  });
});

describe('fixed-decimal formatters', () => {
  it.each<[(v: number | null | undefined) => string, number, string]>([
    [fmtCoord, 42.2246601, '42.224660'],
    [fmtHeading, 356.64, '356.6'],
    [fmtSpeed, 0.2049, '0.20'],
    [fmtMeters1, 7.649, '7.6'],
    [fmtAngle2, -1.2345, '-1.23'],
  ])('%o formats %s as %s', (fmt, input, expected) => {
    // GIVEN: a numeric value
    // WHEN: formatted
    // THEN: the fixed decimal count for that field is applied
    expect(fmt(input)).toBe(expected);
  });

  it.each<[(v: number | null | undefined) => string]>([
    [fmtCoord],
    [fmtHeading],
    [fmtSpeed],
    [fmtMeters1],
    [fmtAngle2],
  ])('%o formats absent values as an em dash', (fmt) => {
    // GIVEN: an absent value
    // WHEN: formatted
    // THEN: em dash, never a plausible zero
    expect(fmt(null)).toBe('—');
    expect(fmt(undefined)).toBe('—');
  });
});

describe('fmtWaypointPos', () => {
  it('formats lat/lon at 4 decimals', () => {
    // GIVEN: a waypoint position
    // WHEN: formatted
    // THEN: "lat, lon" at 4 decimals each
    expect(fmtWaypointPos(42.22466, -80.064041)).toBe('42.2247, -80.0640');
  });
});

describe('UTC time formatters', () => {
  it('fmtEtaZ formats HH:MMZ in UTC', () => {
    // GIVEN: an epoch timestamp
    // WHEN: formatted as an ETA
    // THEN: zero-padded HH:MMZ in UTC
    expect(fmtEtaZ(Date.UTC(2026, 7, 6, 14, 31, 59))).toBe('14:31Z');
    expect(fmtEtaZ(Date.UTC(2026, 0, 2, 3, 4, 5))).toBe('03:04Z');
  });

  it('fmtClockZ formats HH:MM:SSZ in UTC', () => {
    // GIVEN: an epoch timestamp
    // WHEN: formatted as a clock reading
    // THEN: zero-padded HH:MM:SSZ in UTC
    expect(fmtClockZ(Date.UTC(2026, 7, 6, 14, 31, 59))).toBe('14:31:59Z');
    expect(fmtClockZ(Date.UTC(2026, 0, 2, 3, 4, 5))).toBe('03:04:05Z');
  });
});

describe('fmtChannelValue', () => {
  it.each<[number | null | undefined, string, string]>([
    [1.234, 'deg', '1.23°'],
    [356.6, '°', '356.60°'],
    [0.2049, 'm/s', '0.20 m/s'],
    [7.65, 'm', '7.65 m'],
    [null, 'deg', '—'],
    [undefined, 'm/s', '—'],
  ])('formats %s %s as %s', (value, unit, expected) => {
    // GIVEN: a channel value and its unit
    // WHEN: formatted
    // THEN: degrees join the symbol with no space, other units get a space, absent is an em dash
    expect(fmtChannelValue(value, unit)).toBe(expected);
  });
});

describe('fmtElevation', () => {
  it.each<[Elevation, string]>([
    [{ value: 0, ref: 'DEPTH' }, '0 m depth'],
    [{ value: 3, ref: 'DEPTH' }, '3 m depth'],
    [{ value: 2.5, ref: 'DEPTH' }, '2.5 m depth'],
    [{ value: 2, ref: 'ASF' }, '2 m above floor'],
    [{ value: 1.04, ref: 'ASF' }, '1 m above floor'],
    [{ value: 4, ref: 'AGL' }, '4 m above ground'],
    [{ value: 10.5, ref: 'MSL' }, '10.5 m MSL'],
    [{ value: -12, ref: 'GEODETIC' }, '-12 m ellipsoid'],
  ])('formats %o as %s', (input, expected) => {
    // GIVEN: an elevation value with a reference frame
    // WHEN: formatted
    // THEN: at most 1 decimal with trailing .0 stripped, suffixed per reference frame
    expect(fmtElevation(input)).toBe(expected);
  });
});

describe('fmtElapsed', () => {
  it('pads to MM:SS below an hour', () => {
    // GIVEN: durations under an hour
    // WHEN: formatted
    // THEN: minutes and seconds are both two digits
    expect(fmtElapsed(0)).toBe('00:00');
    expect(fmtElapsed(5_000)).toBe('00:05');
    expect(fmtElapsed(90_000)).toBe('01:30');
    expect(fmtElapsed(3_599_000)).toBe('59:59');
  });

  it('grows to H:MM:SS past an hour rather than overflowing minutes', () => {
    // GIVEN: durations of an hour or more
    // WHEN: formatted
    // THEN: an hours field appears
    expect(fmtElapsed(3_600_000)).toBe('1:00:00');
    expect(fmtElapsed(7_385_000)).toBe('2:03:05');
  });

  it('returns an em dash for absent or negative durations', () => {
    // GIVEN: no duration, or a clock that moved backwards
    // WHEN: formatted
    // THEN: nothing is claimed
    expect(fmtElapsed(null)).toBe('—');
    expect(fmtElapsed(undefined)).toBe('—');
    expect(fmtElapsed(-1)).toBe('—');
  });
});
