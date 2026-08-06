import { useEffect, useRef } from 'react';

import { computeGraticuleFrame } from '@/components/map/layers/graticule';
import type { MapLibreMap } from '@/components/map/MapLibreMap';
import styles from '@/components/map/SvgOverlay.module.css';
import { ZoneLabel } from '@/components/map/ZoneLabel';
import { fromEnu, toEnu } from '@/geo/enu';
import { gridStepMeters } from '@/lib/gridStep';
import { breadcrumbs } from '@/telemetry/breadcrumb';
import type { BreadcrumbAccumulator } from '@/telemetry/breadcrumb';
import { telemetryBus } from '@/telemetry/TelemetryBus';
import type { TelemetryBus } from '@/telemetry/TelemetryBus';

const SVG_NS = 'http://www.w3.org/2000/svg';
const OWNSHIP_PATH = 'M0,-11 L7,9 L0,4 L-7,9 Z';
const OWNSHIP_RING_RADIUS_PX = 16;
const LABEL_EDGE_X = 4;
const LABEL_ABOVE_LINE_PX = 3;
const LABEL_RIGHT_OF_LINE_PX = 2;
const LABEL_BOTTOM_PX = 6;
const MAX_LABELS = 80;

interface GridLabel {
  text: string;
  x: number;
  y: number;
}

function syncLabelPool(host: SVGGElement, labels: GridLabel[]): void {
  while (host.childNodes.length > labels.length) {
    host.removeChild(host.childNodes[host.childNodes.length - 1] as ChildNode);
  }
  while (host.childNodes.length < labels.length) {
    host.appendChild(document.createElementNS(SVG_NS, 'text'));
  }
  labels.forEach((label, i) => {
    const node = host.childNodes[i] as SVGTextElement;
    node.setAttribute('x', String(label.x));
    node.setAttribute('y', String(label.y));
    if (node.textContent !== label.text) {
      node.textContent = label.text;
    }
  });
}

export interface SvgOverlayProps {
  map: MapLibreMap;
  bus?: TelemetryBus;
  crumbs?: BreadcrumbAccumulator;
}

export function SvgOverlay({ map, bus = telemetryBus, crumbs = breadcrumbs }: SvgOverlayProps) {
  const ownshipRef = useRef<SVGGElement | null>(null);
  const labelsRef = useRef<SVGGElement | null>(null);

  useEffect(() => {
    const sync = (): void => {
      const ownship = ownshipRef.current;
      const labelHost = labelsRef.current;
      if (ownship === null || labelHost === null) {
        return;
      }
      const pose = bus.latestPose;
      if (pose.lat == null || pose.lon == null) {
        ownship.setAttribute('display', 'none');
      } else {
        const p = map.project({ lat: pose.lat, lon: pose.lon });
        ownship.setAttribute(
          'transform',
          `translate(${String(p.x)},${String(p.y)}) rotate(${String(pose.hdgTrue ?? 0)})`,
        );
        ownship.removeAttribute('display');
      }

      const origin = crumbs.origin();
      if (origin === null) {
        syncLabelPool(labelHost, []);
        return;
      }
      const { width, height } = map.sizePx();
      const frame = computeGraticuleFrame(
        origin,
        map.getBounds(),
        gridStepMeters(map.metersPerPixel()),
      );
      const centerGeo = map.unproject(width / 2, height / 2);
      const centerEnu = toEnu(origin, centerGeo.lat, centerGeo.lon);
      // Zoomed way out, huge grid steps map to ENU offsets past the poles;
      // projecting those throws inside MapLibre, so skip them.
      const projectEnu = (e: number, n: number) => {
        const geo = fromEnu(origin, e, n);
        return Math.abs(geo.lat) <= 90 && Math.abs(geo.lon) <= 180 ? map.project(geo) : null;
      };
      const labels: GridLabel[] = [];
      for (const e of frame.eValues) {
        const p = projectEnu(e, centerEnu.n);
        if (p !== null && p.x >= 0 && p.x <= width) {
          labels.push({
            text: `E${String(Math.round(e))}`,
            x: p.x + LABEL_RIGHT_OF_LINE_PX,
            y: height - LABEL_BOTTOM_PX,
          });
        }
      }
      for (const n of frame.nValues) {
        const p = projectEnu(centerEnu.e, n);
        if (p !== null && p.y >= 0 && p.y <= height) {
          labels.push({
            text: `N${String(Math.round(n))}`,
            x: LABEL_EDGE_X,
            y: p.y - LABEL_ABOVE_LINE_PX,
          });
        }
      }
      syncLabelPool(labelHost, labels.slice(0, MAX_LABELS));
    };

    const offRender = map.on('render', sync);
    const offBus = bus.subscribe(sync);
    sync();
    return () => {
      offRender();
      offBus();
    };
  }, [map, bus, crumbs]);

  return (
    <svg className={styles.overlay} data-testid="map-svg-overlay">
      <g ref={labelsRef} className={styles.gridLabels} />
      <ZoneLabel map={map} />
      <g ref={ownshipRef} display="none">
        <path d={OWNSHIP_PATH} className={styles.ownshipBody} />
        <circle r={OWNSHIP_RING_RADIUS_PX} className={styles.ownshipRing} />
      </g>
    </svg>
  );
}
