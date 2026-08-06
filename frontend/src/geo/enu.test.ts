import { fromEnu, makeEnuOrigin, toEnu } from '@/geo/enu';

const WGS84_A = 6378137;
const WGS84_F = 1 / 298.257223563;
const DEG = Math.PI / 180;

function vincentyDistanceM(lat1: number, lon1: number, lat2: number, lon2: number): number {
  const b = WGS84_A * (1 - WGS84_F);
  const bigL = (lon2 - lon1) * DEG;
  const u1 = Math.atan((1 - WGS84_F) * Math.tan(lat1 * DEG));
  const u2 = Math.atan((1 - WGS84_F) * Math.tan(lat2 * DEG));
  const sinU1 = Math.sin(u1);
  const cosU1 = Math.cos(u1);
  const sinU2 = Math.sin(u2);
  const cosU2 = Math.cos(u2);
  let lambda = bigL;
  let sinSigma = 0;
  let cosSigma = 1;
  let sigma = 0;
  let cos2Alpha = 1;
  let cos2SigmaM = 0;
  for (let i = 0; i < 200; i += 1) {
    const sinLambda = Math.sin(lambda);
    const cosLambda = Math.cos(lambda);
    const a1 = cosU2 * sinLambda;
    const a2 = cosU1 * sinU2 - sinU1 * cosU2 * cosLambda;
    sinSigma = Math.sqrt(a1 * a1 + a2 * a2);
    if (sinSigma === 0) {
      return 0;
    }
    cosSigma = sinU1 * sinU2 + cosU1 * cosU2 * cosLambda;
    sigma = Math.atan2(sinSigma, cosSigma);
    const sinAlpha = (cosU1 * cosU2 * sinLambda) / sinSigma;
    cos2Alpha = 1 - sinAlpha * sinAlpha;
    cos2SigmaM = cos2Alpha === 0 ? 0 : cosSigma - (2 * sinU1 * sinU2) / cos2Alpha;
    const c = (WGS84_F / 16) * cos2Alpha * (4 + WGS84_F * (4 - 3 * cos2Alpha));
    const previous = lambda;
    lambda =
      bigL +
      (1 - c) *
        WGS84_F *
        sinAlpha *
        (sigma + c * sinSigma * (cos2SigmaM + c * cosSigma * (-1 + 2 * cos2SigmaM * cos2SigmaM)));
    if (Math.abs(lambda - previous) < 1e-13) {
      break;
    }
  }
  const uSq = (cos2Alpha * (WGS84_A * WGS84_A - b * b)) / (b * b);
  const bigA = 1 + (uSq / 16384) * (4096 + uSq * (-768 + uSq * (320 - 175 * uSq)));
  const bigB = (uSq / 1024) * (256 + uSq * (-128 + uSq * (74 - 47 * uSq)));
  const deltaSigma =
    bigB *
    sinSigma *
    (cos2SigmaM +
      (bigB / 4) *
        (cosSigma * (-1 + 2 * cos2SigmaM * cos2SigmaM) -
          (bigB / 6) *
            cos2SigmaM *
            (-3 + 4 * sinSigma * sinSigma) *
            (-3 + 4 * cos2SigmaM * cos2SigmaM)));
  return b * bigA * (sigma - deltaSigma);
}

const ORIGIN_LAT = 42.218514;
const ORIGIN_LON = -80.065171;

describe('enu', () => {
  it('round-trips ENU coordinates back to the same lat/lon', () => {
    // GIVEN: an origin at the simulated vehicle's first fix
    const origin = makeEnuOrigin(ORIGIN_LAT, ORIGIN_LON);

    // WHEN: points up to 10 km out are converted to ENU and back
    for (const e of [-10000, -3000, -0.5, 0, 0.5, 3000, 10000]) {
      for (const n of [-10000, -137.5, 0, 137.5, 10000]) {
        const geo = fromEnu(origin, e, n);
        const back = toEnu(origin, geo.lat, geo.lon);

        // THEN: the round trip reproduces the ENU point to well under a millimeter
        expect(Math.abs(back.e - e)).toBeLessThan(1e-6);
        expect(Math.abs(back.n - n)).toBeLessThan(1e-6);
      }
    }
  });

  it('matches geodesic range within 0.1 m at 5 km in every direction', () => {
    // GIVEN: an origin at mid-latitude
    const origin = makeEnuOrigin(ORIGIN_LAT, ORIGIN_LON);

    // WHEN: points 5 km away are generated on 8 bearings via the inverse mapping
    for (let bearingDeg = 0; bearingDeg < 360; bearingDeg += 45) {
      const e = 5000 * Math.sin(bearingDeg * DEG);
      const n = 5000 * Math.cos(bearingDeg * DEG);
      const geo = fromEnu(origin, e, n);

      // THEN: the true (Vincenty) distance from the origin agrees within 0.1 m
      const trueM = vincentyDistanceM(ORIGIN_LAT, ORIGIN_LON, geo.lat, geo.lon);
      expect(Math.abs(trueM - 5000)).toBeLessThan(0.1);
    }
  });

  it('stays within 0.1 m at 10 km and at a high-latitude origin', () => {
    // GIVEN: origins at 42 N and 60 N
    for (const [lat, lon] of [
      [ORIGIN_LAT, ORIGIN_LON],
      [60.0, 5.0],
    ] as const) {
      const origin = makeEnuOrigin(lat, lon);

      // WHEN: points 10 km away are generated on 8 bearings
      for (let bearingDeg = 0; bearingDeg < 360; bearingDeg += 45) {
        const e = 10000 * Math.sin(bearingDeg * DEG);
        const n = 10000 * Math.cos(bearingDeg * DEG);
        const geo = fromEnu(origin, e, n);

        // THEN: the geodesic range agrees within 0.1 m
        const trueM = vincentyDistanceM(lat, lon, geo.lat, geo.lon);
        expect(Math.abs(trueM - 10000)).toBeLessThan(0.1);
      }
    }
  });
});
