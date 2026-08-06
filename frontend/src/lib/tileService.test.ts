import { buildTileUrl, serviceNameFromUrl } from '@/lib/tileService';

describe('serviceNameFromUrl', () => {
  it('names a service after the URL hostname', () => {
    // GIVEN: a tile URL template
    // WHEN: deriving the service name
    // THEN: the hostname is used
    expect(serviceNameFromUrl('https://tiles.example.com/{z}/{x}/{y}.png')).toBe(
      'tiles.example.com',
    );
  });

  it('falls back for unparseable URLs', () => {
    // GIVEN: junk input
    // WHEN: deriving the service name
    // THEN: the generic fallback is used
    expect(serviceNameFromUrl('not a url')).toBe('Tile service');
    expect(serviceNameFromUrl('')).toBe('Tile service');
  });
});

describe('buildTileUrl', () => {
  it('returns the template untouched without auth', () => {
    // GIVEN: no auth token
    // WHEN: building the tile URL
    // THEN: the template passes through
    expect(buildTileUrl('https://t.example.com/{z}/{x}/{y}.png')).toBe(
      'https://t.example.com/{z}/{x}/{y}.png',
    );
    expect(buildTileUrl('https://t.example.com/{z}/{x}/{y}.png', '')).toBe(
      'https://t.example.com/{z}/{x}/{y}.png',
    );
  });

  it('appends key=value auth as a query parameter', () => {
    // GIVEN: an auth string that is already a query pair
    // WHEN: building the tile URL
    // THEN: it is appended with ? or & as appropriate
    expect(buildTileUrl('https://t.example.com/{z}/{x}/{y}.png', 'key=abc')).toBe(
      'https://t.example.com/{z}/{x}/{y}.png?key=abc',
    );
    expect(buildTileUrl('https://t.example.com/{z}/{x}/{y}.png?style=day', 'key=abc')).toBe(
      'https://t.example.com/{z}/{x}/{y}.png?style=day&key=abc',
    );
  });

  it('wraps a bare token in a token parameter with encoding', () => {
    // GIVEN: a bare token with a reserved character
    // WHEN: building the tile URL
    // THEN: it becomes an encoded token= parameter
    expect(buildTileUrl('https://t.example.com/{z}/{x}/{y}.png', 'a&b')).toBe(
      'https://t.example.com/{z}/{x}/{y}.png?token=a%26b',
    );
  });
});
