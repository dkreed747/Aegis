import styles from '@/components/common/StatusWord.module.css';

export type StatusTone = 'green' | 'amber' | 'red' | 'blue' | 'muted' | 'faint';

export function StatusWord({ word, tone }: { word: string; tone: StatusTone }) {
  return <span className={`${styles.word ?? ''} ${styles[tone] ?? ''}`}>{word}</span>;
}
