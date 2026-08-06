import { StrictMode } from 'react';

import { act, fireEvent, render, screen, waitFor } from '@testing-library/react';

import type { GeoTiffTransport } from '@/components/map/geotiff/geotiffPipeline';
import type { GeoTiffParseResult } from '@/components/map/geotiff/geotiffProtocol';
import { MapView } from '@/components/map/MapView';
import { useStore } from '@/store';
import { seedOverlays } from '@/store/overlaysSlice';
import { BreadcrumbAccumulator } from '@/telemetry/breadcrumb';
import { TelemetryBus } from '@/telemetry/TelemetryBus';

import { MockMap } from '../../../tests/setup/maplibre-gl-mock';
import type { MockLayerSpec } from '../../../tests/setup/maplibre-gl-mock';

const LAT = 42.218514;
const LON = -80.065171;

describe('MapView', () => {
  beforeEach(() => {
    MockMap.instances.length = 0;
    useStore.setState({ theme: 'dark', selectedVehicleId: null });
  });

  it('keeps a single live north-up offline map under StrictMode', () => {
    // GIVEN: a fresh bus and breadcrumb accumulator
    const bus = new TelemetryBus();
    const crumbs = new BreadcrumbAccumulator();

    // WHEN: MapView mounts under StrictMode (mount, unmount, remount)
    render(
      <StrictMode>
        <MapView bus={bus} crumbs={crumbs} />
      </StrictMode>,
    );

    // THEN: two maps were constructed but only the second is alive
    expect(MockMap.instances).toHaveLength(2);
    const [first, live] = MockMap.instances as [MockMap, MockMap];
    expect(first.removed).toBe(true);
    expect(live.removed).toBe(false);

    // THEN: the style is offline — no sources, a single background layer, no sprite/glyphs
    const style = live.options.style;
    expect(style.sources).toEqual({});
    expect(style.layers).toHaveLength(1);
    expect(style.layers[0]?.type).toBe('background');
    expect('sprite' in style).toBe(false);
    expect('glyphs' in style).toBe(false);

    // THEN: rotation and pitch are locked north-up
    expect(live.options.dragRotate).toBe(false);
    expect(live.options.pitchWithRotate).toBe(false);
    expect(live.options.touchPitch).toBe(false);
    expect(live.options.rollEnabled).toBe(false);
    expect(live.options.maxPitch).toBe(0);
    expect(live.keyboardRotationDisabled).toBe(true);
    expect(live.touchRotationDisabled).toBe(true);

    // THEN: graticule, mission-feature and breadcrumb sources/layers are installed once,
    // with feature layers under the breadcrumb per the design z-order
    expect(live.getSource('graticule')).toBeDefined();
    expect(live.getSource('features')).toBeDefined();
    expect(live.getSource('breadcrumb')).toBeDefined();
    const layerIds = live.layers.map((layer: MockLayerSpec) => layer.id);
    expect(layerIds).toEqual([
      'graticule-lines',
      'features-fill',
      'features-line-solid',
      'features-line-dashed',
      'features-point',
      'breadcrumb-line',
    ]);
    expect(live.getLayer('breadcrumb-line')?.paint?.['line-color']).toBe('#58a6ff');
    expect(live.getLayer('breadcrumb-line')?.paint?.['line-width']).toBe(2);
    expect(live.getLayer('breadcrumb-line')?.layout?.['line-cap']).toBe('round');
  });

  it('fits to the first fix, draws the breadcrumb line and the ownship marker', () => {
    // GIVEN: a bus with a pose and an accumulator with two track points
    const bus = new TelemetryBus();
    bus.seedPose({ lat: LAT, lon: LON, hdgTrue: 356.6 });
    const crumbs = new BreadcrumbAccumulator();
    crumbs.push(LAT, LON, 0);
    crumbs.push(LAT + 0.0001, LON, 100);

    // WHEN: MapView mounts
    render(<MapView bus={bus} crumbs={crumbs} />);
    const live = MockMap.instances[MockMap.instances.length - 1] as MockMap;

    // THEN: the view fits once over the ownship position with padding 60 / maxZoom 16
    expect(live.fitBoundsCalls).toHaveLength(1);
    expect(live.fitBoundsCalls[0]?.[0]).toEqual([
      [LON, LAT],
      [LON, LAT],
    ]);
    expect(live.fitBoundsCalls[0]?.[1]).toMatchObject({ padding: 60, maxZoom: 16 });

    // THEN: the breadcrumb source holds the [lon, lat] line
    const breadcrumbData = live.getSource('breadcrumb')?.data as {
      features: { geometry: { coordinates: [number, number][] } }[];
    };
    expect(breadcrumbData.features).toHaveLength(1);
    expect(breadcrumbData.features[0]?.geometry.coordinates).toEqual([
      [LON, LAT],
      [LON, LAT + 0.0001],
    ]);

    // THEN: the graticule source was populated for the session origin
    const graticuleData = live.getSource('graticule')?.data as { features: unknown[] };
    expect(graticuleData.features).toHaveLength(1);

    // THEN: the ownship marker is visible and rotated to hdgTrue
    const overlay = screen.getByTestId('map-svg-overlay');
    const ownship = overlay.querySelector('g[transform]');
    expect(ownship).not.toBeNull();
    expect(ownship?.getAttribute('transform')).toContain('rotate(356.6)');
    expect(ownship?.getAttribute('display')).toBeNull();
  });

  it('hides the ownship marker and shows the pill placeholder with no data', () => {
    // GIVEN: an empty bus and accumulator
    const bus = new TelemetryBus();
    const crumbs = new BreadcrumbAccumulator();

    // WHEN: MapView mounts
    const { container } = render(<MapView bus={bus} crumbs={crumbs} />);
    const live = MockMap.instances[MockMap.instances.length - 1] as MockMap;

    // THEN: no fit happened and the ownship group stays hidden
    expect(live.fitBoundsCalls).toHaveLength(0);
    const overlay = screen.getByTestId('map-svg-overlay');
    const hidden = overlay.querySelector('g[display="none"]');
    expect(hidden).not.toBeNull();

    // THEN: the cursor pill shows the em-dash placeholder with a grid step
    expect(container.textContent).toMatch(/—, — · grid [\d.]+ m/);
  });

  it('re-applies layer paint when the theme flips', () => {
    // GIVEN: a mounted MapView in dark theme
    const bus = new TelemetryBus();
    const crumbs = new BreadcrumbAccumulator();
    render(<MapView bus={bus} crumbs={crumbs} />);
    const live = MockMap.instances[MockMap.instances.length - 1] as MockMap;
    live.paintCalls.length = 0;

    // WHEN: the theme flips to light
    act(() => {
      useStore.setState({ theme: 'light' });
    });

    // THEN: background, graticule and breadcrumb paints are batch-updated to light tokens
    expect(live.paintCalls).toContainEqual(['background', 'background-color', '#e9ebee']);
    expect(live.paintCalls).toContainEqual(['breadcrumb-line', 'line-color', '#2f6fbd']);
    expect(live.paintCalls).toContainEqual([
      'graticule-lines',
      'line-color',
      'rgba(28,30,34,0.06)',
    ]);
  });
});

class FakeGeoTiffTransport implements GeoTiffTransport {
  readonly parsedFiles: string[] = [];
  private readonly result: GeoTiffParseResult;

  constructor(result: GeoTiffParseResult) {
    this.result = result;
  }

  parse(file: File): Promise<GeoTiffParseResult> {
    this.parsedFiles.push(file.name);
    return Promise.resolve(this.result);
  }
}

const OK_RESULT: GeoTiffParseResult = {
  ok: true,
  bitmap: { width: 2, height: 2 } as unknown as ImageBitmap,
  coordinates: [
    [-80.1, 42.3],
    [-80.0, 42.3],
    [-80.0, 42.2],
    [-80.1, 42.2],
  ],
};

describe('MapView overlay drag & drop', () => {
  beforeEach(() => {
    MockMap.instances.length = 0;
    useStore.setState({
      theme: 'dark',
      selectedVehicleId: null,
      overlays: seedOverlays(),
      popover: null,
      toast: null,
    });
  });

  function renderMapView(transport: GeoTiffTransport): { root: HTMLElement; live: MockMap } {
    const view = render(
      <MapView
        bus={new TelemetryBus()}
        crumbs={new BreadcrumbAccumulator()}
        geoTiffTransport={transport}
      />,
    );
    const root = view.container.firstChild as HTMLElement;
    const live = MockMap.instances[MockMap.instances.length - 1] as MockMap;
    return { root, live };
  }

  it('shows the drop target while dragging and hides it on leave', () => {
    // GIVEN: a mounted MapView
    const { root } = renderMapView(new FakeGeoTiffTransport({ ok: false, reason: 'unreadable' }));

    // WHEN: files drag over the map
    fireEvent.dragOver(root);

    // THEN: the inset drop target appears
    expect(screen.getByTestId('map-drop-target')).toBeInTheDocument();

    // WHEN: the drag leaves the map entirely
    fireEvent.dragLeave(root);

    // THEN: the drop target hides
    expect(screen.queryByTestId('map-drop-target')).toBeNull();
  });

  it('adds a dropped GeoTIFF, opens the popover and attaches the decoded bitmap', async () => {
    // GIVEN: a transport that decodes successfully
    const transport = new FakeGeoTiffTransport(OK_RESULT);
    const { root, live } = renderMapView(transport);

    // WHEN: dropping a .tif on the map
    await act(async () => {
      fireEvent.dragOver(root);
      fireEvent.drop(root, {
        dataTransfer: { files: [new File([''], 'survey_pass2.tif')] },
      });
      await Promise.resolve();
    });

    // THEN: an enabled removable LOCAL row exists with the derived name
    const row = useStore.getState().overlays.find((r) => r.removable);
    expect(row).toMatchObject({
      name: 'survey_pass2',
      source: 'survey_pass2.tif · GeoTIFF · dropped',
      badge: 'LOCAL',
      on: true,
    });

    // THEN: the popover opened, the exact toast fired, the drop target cleared
    expect(useStore.getState().popover).toBe('layers');
    expect(useStore.getState().toast?.text).toBe('Added 1 overlay');
    expect(screen.queryByTestId('map-drop-target')).toBeNull();

    // THEN: the decoded bitmap attached as a canvas source under the zones fill layer
    expect(transport.parsedFiles).toEqual(['survey_pass2.tif']);
    const rowId = row?.id ?? '';
    await waitFor(() => {
      expect(live.getSource(`overlay-${rowId}`)).toBeDefined();
    });
    const ids = live.layers.map((layer: MockLayerSpec) => layer.id);
    expect(ids.indexOf(`overlay-${rowId}-layer`)).toBeLessThan(ids.indexOf('features-fill'));
  });

  it('rejects non-GeoTIFF drops with the exact toast and adds nothing', () => {
    // GIVEN: a mounted MapView
    const transport = new FakeGeoTiffTransport(OK_RESULT);
    const { root } = renderMapView(transport);

    // WHEN: dropping a text file
    fireEvent.drop(root, { dataTransfer: { files: [new File([''], 'notes.txt')] } });

    // THEN: no row is added, the popover stays shut, the rejection toast shows
    expect(useStore.getState().overlays).toHaveLength(3);
    expect(useStore.getState().popover).toBeNull();
    expect(useStore.getState().toast?.text).toBe('Only .tif / .geotiff files can be overlaid');
    expect(transport.parsedFiles).toEqual([]);
  });

  it('adds the GeoTIFF and still warns about rejects on a mixed drop', async () => {
    // GIVEN: a transport that decodes successfully
    const transport = new FakeGeoTiffTransport(OK_RESULT);
    const { root } = renderMapView(transport);

    // WHEN: dropping one .tif and one .txt together
    await act(async () => {
      fireEvent.drop(root, {
        dataTransfer: { files: [new File([''], 'a.tif'), new File([''], 'notes.txt')] },
      });
      await Promise.resolve();
    });

    // THEN: the GeoTIFF row is added and the rejection toast fires last
    expect(useStore.getState().overlays.some((r) => r.name === 'a')).toBe(true);
    expect(useStore.getState().toast?.text).toBe('Only .tif / .geotiff files can be overlaid');
    expect(transport.parsedFiles).toEqual(['a.tif']);
  });

  it('surfaces pipeline failures as specific toasts without attaching a source', async () => {
    // GIVEN: a transport that rejects the coordinate system
    const transport = new FakeGeoTiffTransport({ ok: false, reason: 'crs' });
    const { root, live } = renderMapView(transport);

    // WHEN: dropping the file
    await act(async () => {
      fireEvent.drop(root, { dataTransfer: { files: [new File([''], 'utm_grid.tif')] } });
      await Promise.resolve();
    });

    // THEN: the exact failure toast replaces the added toast
    await waitFor(() => {
      expect(useStore.getState().toast?.text).toBe('utm_grid: unsupported coordinate system');
    });

    // THEN: no overlay source was attached
    const overlaySources = [...live.sources.keys()].filter((id) => id.startsWith('overlay-'));
    expect(overlaySources).toEqual([]);
  });
});
