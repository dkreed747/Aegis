import {
  droppedTiffSource,
  overlayNameFromFilename,
  partitionOverlayDrop,
} from '@/lib/overlayDrop';

function named(...names: string[]): { name: string }[] {
  return names.map((name) => ({ name }));
}

describe('partitionOverlayDrop', () => {
  it('matches .tif, .tiff and .geotiff case-insensitively', () => {
    // GIVEN: files with every accepted extension plus impostors
    const files = named('a.tif', 'b.tiff', 'c.geotiff', 'D.TIF', 'tif.txt', 'e.tif.png');

    // WHEN: partitioning the drop
    const { matched } = partitionOverlayDrop(files);

    // THEN: only real GeoTIFF extensions match
    expect(matched.map((file) => file.name)).toEqual(['a.tif', 'b.tiff', 'c.geotiff', 'D.TIF']);
  });

  it('announces a single added overlay', () => {
    // GIVEN: one matching file
    // WHEN: partitioning
    const { toasts } = partitionOverlayDrop(named('survey.tif'));

    // THEN: the singular toast is used
    expect(toasts).toEqual(['Added 1 overlay']);
  });

  it('pluralizes for multiple added overlays', () => {
    // GIVEN: two matching files
    // WHEN: partitioning
    const { toasts } = partitionOverlayDrop(named('a.tif', 'b.tiff'));

    // THEN: the plural toast is used
    expect(toasts).toEqual(['Added 2 overlays']);
  });

  it('emits both toasts for a mixed drop', () => {
    // GIVEN: one GeoTIFF and one rejected file
    // WHEN: partitioning
    const { matched, toasts } = partitionOverlayDrop(named('a.tif', 'notes.txt'));

    // THEN: the added toast comes first, the rejection toast second
    expect(matched.map((file) => file.name)).toEqual(['a.tif']);
    expect(toasts).toEqual(['Added 1 overlay', 'Only .tif / .geotiff files can be overlaid']);
  });

  it('emits only the rejection toast when nothing matches', () => {
    // GIVEN: no matching files
    // WHEN: partitioning
    const { matched, toasts } = partitionOverlayDrop(named('notes.txt'));

    // THEN: nothing is added and the rejection toast shows
    expect(matched).toEqual([]);
    expect(toasts).toEqual(['Only .tif / .geotiff files can be overlaid']);
  });

  it('stays silent for an empty drop', () => {
    // GIVEN: no files at all
    // WHEN: partitioning
    const { matched, toasts } = partitionOverlayDrop([]);

    // THEN: no toasts fire
    expect(matched).toEqual([]);
    expect(toasts).toEqual([]);
  });
});

describe('overlayNameFromFilename', () => {
  it('strips the GeoTIFF extension whatever its case', () => {
    // GIVEN: filenames with each extension
    // WHEN: deriving names
    // THEN: the extension is gone, the rest untouched
    expect(overlayNameFromFilename('site_survey_2026-07.tif')).toBe('site_survey_2026-07');
    expect(overlayNameFromFilename('bathy.TIFF')).toBe('bathy');
    expect(overlayNameFromFilename('chart.geotiff')).toBe('chart');
    expect(overlayNameFromFilename('dotted.name.tif')).toBe('dotted.name');
  });
});

describe('droppedTiffSource', () => {
  it('builds the dropped source detail line', () => {
    // GIVEN: a dropped filename
    // WHEN: building the source line
    // THEN: it matches the design spec format
    expect(droppedTiffSource('survey.tif')).toBe('survey.tif · GeoTIFF · dropped');
  });
});
