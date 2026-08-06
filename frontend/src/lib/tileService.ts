export function serviceNameFromUrl(url: string): string {
  try {
    const hostname = new URL(url).hostname;
    return hostname === '' ? 'Tile service' : hostname;
  } catch {
    return 'Tile service';
  }
}

// Auth strings that already look like a query parameter pass through verbatim;
// bare tokens get a conventional token= key.
export function buildTileUrl(urlTemplate: string, auth?: string): string {
  if (auth === undefined || auth === '') {
    return urlTemplate;
  }
  const param = auth.includes('=') ? auth : `token=${encodeURIComponent(auth)}`;
  return `${urlTemplate}${urlTemplate.includes('?') ? '&' : '?'}${param}`;
}
