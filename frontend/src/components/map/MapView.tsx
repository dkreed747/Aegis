import { useCallback, useEffect, useRef, useState } from 'react';
import type { DragEvent } from 'react';

import { CursorPill } from '@/components/map/CursorPill';
import { DropTarget } from '@/components/map/DropTarget';
import {
  geoTiffWorkerTransport,
  loadGeoTiffOverlay,
} from '@/components/map/geotiff/geotiffPipeline';
import type { GeoTiffTransport } from '@/components/map/geotiff/geotiffPipeline';
import { installBreadcrumbLayer, updateBreadcrumbLayer } from '@/components/map/layers/breadcrumb';
import { installFeaturesLayer, updateFeaturesLayer } from '@/components/map/layers/features';
import {
  buildGraticuleGeoJson,
  clearGraticuleLayer,
  computeGraticuleFrame,
  GRATICULE_SOURCE_ID,
  installGraticuleLayer,
} from '@/components/map/layers/graticule';
import { OVERLAY_BEFORE_LAYER_ID, syncOverlayLayers } from '@/components/map/layers/overlays';
import { MapLibreMap } from '@/components/map/MapLibreMap';
import styles from '@/components/map/MapView.module.css';
import { OverlaysButton } from '@/components/map/OverlaysButton';
import { SvgOverlay } from '@/components/map/SvgOverlay';
import { gridStepMeters } from '@/lib/gridStep';
import {
  droppedTiffSource,
  overlayNameFromFilename,
  partitionOverlayDrop,
} from '@/lib/overlayDrop';
import { useStore } from '@/store';
import { newOverlayId } from '@/store/overlaysSlice';
import { breadcrumbs } from '@/telemetry/breadcrumb';
import type { BreadcrumbAccumulator } from '@/telemetry/breadcrumb';
import { telemetryBus } from '@/telemetry/TelemetryBus';
import type { TelemetryBus } from '@/telemetry/TelemetryBus';
import { LAYER_TOKENS } from '@/theme/themes';

const FIT_PADDING_PX = 60;
const FIT_MAX_ZOOM = 16;

export interface MapViewProps {
  bus?: TelemetryBus;
  crumbs?: BreadcrumbAccumulator;
  geoTiffTransport?: GeoTiffTransport;
}

export function MapView({
  bus = telemetryBus,
  crumbs = breadcrumbs,
  geoTiffTransport = geoTiffWorkerTransport,
}: MapViewProps) {
  const hostRef = useRef<HTMLDivElement | null>(null);
  const [map, setMap] = useState<MapLibreMap | null>(null);
  const [dragging, setDragging] = useState(false);
  const fittedRef = useRef(false);
  const theme = useStore((state) => state.theme);
  const selectedVehicleId = useStore((state) => state.selectedVehicleId);
  const features = useStore((state) => state.features);
  const selectedZone = useStore((state) => state.selectedZone);
  const overlays = useStore((state) => state.overlays);

  useEffect(() => {
    const host = hostRef.current;
    if (host === null) {
      return undefined;
    }
    const created = new MapLibreMap(host, LAYER_TOKENS[useStore.getState().theme]);
    let disposed = false;
    created.onceLoaded(() => {
      if (disposed) {
        return;
      }
      const tokens = LAYER_TOKENS[useStore.getState().theme];
      installGraticuleLayer(created, tokens);
      installFeaturesLayer(created);
      installBreadcrumbLayer(created, tokens);
      setMap(created);
    });
    return () => {
      disposed = true;
      setMap(null);
      created.remove();
    };
  }, []);

  useEffect(() => {
    map?.applyTheme(LAYER_TOKENS[theme]);
  }, [map, theme]);

  useEffect(() => {
    if (map !== null) {
      updateFeaturesLayer(map, features, selectedZone, LAYER_TOKENS[theme]);
    }
  }, [map, features, selectedZone, theme]);

  useEffect(() => {
    if (map !== null) {
      syncOverlayLayers(map, overlays);
    }
  }, [map, overlays]);

  const handleDrop = useCallback(
    (files: readonly File[]) => {
      const state = useStore.getState();
      const { matched, toasts } = partitionOverlayDrop(files);
      const drops = matched.map((file) => ({
        id: newOverlayId('tiff'),
        name: overlayNameFromFilename(file.name),
        source: droppedTiffSource(file.name),
        file,
      }));
      if (drops.length > 0) {
        state.addTiffOverlays(drops);
        state.setPopover('layers');
      }
      for (const text of toasts) {
        state.showToast(text);
      }
      for (const drop of drops) {
        if (map === null) {
          continue;
        }
        void loadGeoTiffOverlay(
          map,
          drop.id,
          drop.file,
          OVERLAY_BEFORE_LAYER_ID,
          geoTiffTransport,
        ).then((failureToast) => {
          if (failureToast !== null) {
            useStore.getState().showToast(failureToast);
          }
          syncOverlayLayers(map, useStore.getState().overlays);
        });
      }
    },
    [map, geoTiffTransport],
  );

  useEffect(() => {
    fittedRef.current = false;
  }, [selectedVehicleId]);

  useEffect(() => {
    if (map === null) {
      return undefined;
    }
    let crumbVersion = -1;
    let gridKey: string | null = null;
    const feed = (): void => {
      if (crumbs.version() !== crumbVersion) {
        crumbVersion = crumbs.version();
        updateBreadcrumbLayer(map, crumbs.positions());
      }
      const pose = bus.latestPose;
      if (!fittedRef.current && pose.lat != null && pose.lon != null) {
        fittedRef.current = true;
        map.fitBounds(
          { west: pose.lon, south: pose.lat, east: pose.lon, north: pose.lat },
          { paddingPx: FIT_PADDING_PX, maxZoom: FIT_MAX_ZOOM },
        );
      }
    };
    const syncGrid = (): void => {
      const origin = crumbs.origin();
      if (origin === null) {
        if (gridKey !== null) {
          gridKey = null;
          clearGraticuleLayer(map);
        }
        return;
      }
      const frame = computeGraticuleFrame(
        origin,
        map.getBounds(),
        gridStepMeters(map.metersPerPixel()),
      );
      if (frame.key !== gridKey) {
        gridKey = frame.key;
        map.setGeoJsonData(GRATICULE_SOURCE_ID, buildGraticuleGeoJson(origin, frame));
      }
    };
    const onBus = (): void => {
      feed();
      syncGrid();
    };
    const offBus = bus.subscribe(onBus);
    const offMove = map.on('move', syncGrid);
    onBus();
    return () => {
      offBus();
      offMove();
    };
  }, [map, bus, crumbs]);

  return (
    <div
      className={styles.mapView}
      onDragOver={(event: DragEvent<HTMLDivElement>) => {
        event.preventDefault();
        if (!dragging) {
          setDragging(true);
        }
      }}
      onDragLeave={(event: DragEvent<HTMLDivElement>) => {
        if (
          event.currentTarget === event.target ||
          !event.currentTarget.contains(event.relatedTarget as Node | null)
        ) {
          setDragging(false);
        }
      }}
      onDrop={(event: DragEvent<HTMLDivElement>) => {
        event.preventDefault();
        setDragging(false);
        handleDrop(Array.from(event.dataTransfer.files));
      }}
    >
      <div ref={hostRef} className={styles.canvasHost} data-testid="map-canvas-host" />
      {map !== null && <SvgOverlay map={map} bus={bus} crumbs={crumbs} />}
      {map !== null && <CursorPill map={map} />}
      <OverlaysButton />
      {dragging && <DropTarget />}
    </div>
  );
}
