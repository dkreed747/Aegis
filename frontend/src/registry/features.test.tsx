import {
  buildFeatureCollection,
  registerFeatureRenderer,
  renderFeatureGeoJson,
  resolveFeatureStyle,
} from '@/registry/features';
import { LAYER_TOKENS } from '@/theme/themes';
import type { WireFeature } from '@/transport/wire';

const TOKENS = LAYER_TOKENS.dark;

function polygonFeature(overrides: Partial<WireFeature> = {}): WireFeature {
  return {
    id: 'zone-1',
    kindId: 'conditional',
    specializationTopic: 'UMAA::MM::Conditional::WaterZoneConditionalType',
    label: 'OpArea Alpha',
    styleHint: 'keepIn',
    decoded: true,
    shapes: [
      {
        type: 'polygon',
        points: [
          [42.2215, -80.0693],
          [42.2219, -80.0613],
          [42.2179, -80.0601],
        ],
      },
    ],
    ...overrides,
  };
}

describe('features registry', () => {
  it('draws features with an unknown kindId via the default renderer (fail-open)', () => {
    // GIVEN: a decoded feature whose kindId has no registered renderer
    const feature = polygonFeature({ kindId: 'mystery-kind' });

    // WHEN: the collection is built
    const collection = buildFeatureCollection([feature], null, TOKENS);

    // THEN: the geometry still renders as a closed polygon ring
    expect(collection.features).toHaveLength(1);
    const geometry = collection.features[0]?.geometry;
    expect(geometry?.type).toBe('Polygon');
    if (geometry?.type === 'Polygon') {
      const ring = geometry.coordinates[0] ?? [];
      expect(ring).toHaveLength(4);
      expect(ring[0]).toEqual(ring[ring.length - 1]);
    }
  });

  it('lists decoded:false features with no geometry', () => {
    // GIVEN: an undecoded feature with shapes on the wire
    const feature = polygonFeature({ decoded: false });

    // WHEN: rendered
    const rendered = renderFeatureGeoJson(feature, resolveFeatureStyle(feature, TOKENS), false);

    // THEN: nothing is drawn (the zones list still shows the entry)
    expect(rendered).toEqual([]);
  });

  it('styles keep-in solid green and keep-out dashed red', () => {
    // GIVEN: keep-in and keep-out features
    const keepIn = resolveFeatureStyle(polygonFeature(), TOKENS);
    const keepOut = resolveFeatureStyle(polygonFeature({ styleHint: 'keepOut' }), TOKENS);

    // THEN: colors, fills and dash follow the design tokens
    expect(keepIn).toEqual({ color: TOKENS.green, fillOpacity: 0.06, dashed: false });
    expect(keepOut).toEqual({ color: TOKENS.red, fillOpacity: 0.07, dashed: true });
  });

  it('bumps fill opacity and outline width for the selected feature', () => {
    // GIVEN: two features, one selected
    const a = polygonFeature({ id: 'a' });
    const b = polygonFeature({ id: 'b' });

    // WHEN: the collection is built with b selected
    const collection = buildFeatureCollection([a, b], 'b', TOKENS);

    // THEN: only b carries the highlight paint properties
    const propsA = collection.features[0]?.properties;
    const propsB = collection.features[1]?.properties;
    expect(propsA).toMatchObject({ fillOpacity: 0.06, lineWidth: 1.5 });
    expect(propsB).toMatchObject({ fillOpacity: 0.08, lineWidth: 3 });
  });

  it('tessellates ellipse shapes into a closed 64-segment polygon', () => {
    // GIVEN: an ellipse feature matching the live keep-out zone
    const feature = polygonFeature({
      styleHint: 'keepOut',
      shapes: [
        {
          type: 'ellipse',
          center: [42.220114, -80.063071],
          directionDeg: 45,
          semiMajorM: 130,
          semiMinorM: 60,
        },
      ],
    });

    // WHEN: rendered
    const rendered = renderFeatureGeoJson(feature, resolveFeatureStyle(feature, TOKENS), false);

    // THEN: a single polygon with a 65-point closed ring and the dash flag
    expect(rendered).toHaveLength(1);
    const geometry = rendered[0]?.geometry;
    expect(geometry?.type).toBe('Polygon');
    if (geometry?.type === 'Polygon') {
      expect(geometry.coordinates[0]).toHaveLength(65);
    }
    expect(rendered[0]?.properties).toMatchObject({ dashed: 1 });
  });

  it('lets a registered entry override the default map style', () => {
    // GIVEN: a renderer registered for a custom kind that overrides the color
    registerFeatureRenderer('custom-kind', { mapStyle: () => ({ color: '#123456' }) });
    const feature = polygonFeature({ kindId: 'custom-kind' });

    // WHEN: the style resolves
    const style = resolveFeatureStyle(feature, TOKENS);

    // THEN: the override wins while the defaults remain
    expect(style.color).toBe('#123456');
    expect(style.fillOpacity).toBe(0.06);
  });
});
