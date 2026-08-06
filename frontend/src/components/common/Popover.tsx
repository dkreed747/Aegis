import type { CSSProperties, ReactNode } from 'react';

import styles from '@/components/common/Popover.module.css';
import type { PopoverId } from '@/store/uiSlice';

interface PopoverProps {
  pop: PopoverId;
  className?: string | undefined;
  style?: CSSProperties | undefined;
  children: ReactNode;
}

export function Popover({ pop, className, style, children }: PopoverProps) {
  const classes = className === undefined ? styles.popover : `${styles.popover} ${className}`;
  return (
    <div data-pop={pop} className={classes} {...(style !== undefined ? { style } : {})}>
      {children}
    </div>
  );
}
