import { render, screen } from '@testing-library/react';

import { PayloadsModule } from '@/components/rail/modules/PayloadsModule';
import { payloadsSummary } from '@/components/rail/summaries';
import { payloadDisplayName } from '@/lib/mission';
import { useStore } from '@/store';
import type { WirePayload } from '@/transport/wire';

const SAS: WirePayload = {
  id: 'payload-sas',
  name: 'uri://aegis-sim/sas/hf-900khz',
  state: 'ACTIVE',
  autoOffMode: 'DEACTIVATE',
  ageMs: 500,
};

describe('PayloadsModule', () => {
  beforeEach(() => {
    useStore.getState().clearMission();
  });

  it('derives the display name from the last URI path segment, uppercased', () => {
    // GIVEN: payloads with and without a name URI
    // WHEN: names are derived
    // THEN: the URI tail is uppercased and the fallback is PAYLOAD
    expect(payloadDisplayName(SAS)).toBe('HF-900KHZ');
    expect(payloadDisplayName({ id: 'x', state: 'OFFLINE' })).toBe('PAYLOAD');
    expect(payloadDisplayName({ id: 'y', name: 'ctd', state: 'OFFLINE' })).toBe('CTD');
  });

  it('renders the payload with status word and key/value grid', () => {
    // GIVEN: the SAS payload in the store
    useStore.setState({ payloads: [SAS] });

    // WHEN: the module renders
    render(<PayloadsModule />);

    // THEN: derived name, status word and grid values appear
    expect(screen.getByText('HF-900KHZ')).toBeInTheDocument();
    expect(screen.getAllByText('ACTIVE').length).toBeGreaterThanOrEqual(1);
    expect(screen.getByText('State')).toBeInTheDocument();
    expect(screen.getByText('uri://aegis-sim/sas/hf-900khz')).toBeInTheDocument();
    expect(screen.getByText('DEACTIVATE')).toBeInTheDocument();
  });

  it('renders em dashes for absent optional fields', () => {
    // GIVEN: a payload with no name and no auto-off mode
    useStore.setState({ payloads: [{ id: 'bare', state: 'OFFLINE' }] });

    // WHEN: the module renders
    render(<PayloadsModule />);

    // THEN: the fallback name shows and both optional cells are em dashes
    expect(screen.getByText('PAYLOAD')).toBeInTheDocument();
    expect(screen.getAllByText('—')).toHaveLength(2);
  });

  it('shows an empty state and summary dash with no payloads', () => {
    // GIVEN: no payloads
    // WHEN: the module renders
    render(<PayloadsModule />);

    // THEN: empty message and em-dash summary
    expect(screen.getByText('No payloads reported')).toBeInTheDocument();
    expect(payloadsSummary(useStore.getState())).toBe('—');
  });

  it('summarizes the first payload as name · state', () => {
    // GIVEN: the SAS payload in the store
    useStore.setState({ payloads: [SAS] });

    // WHEN: the collapsed summary is computed
    // THEN: it reads name-ish · state
    expect(payloadsSummary(useStore.getState())).toBe('HF-900KHZ · ACTIVE');
  });
});
