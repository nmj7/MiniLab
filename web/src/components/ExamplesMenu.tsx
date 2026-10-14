// A dropdown of preloaded scripts; choosing one runs it in a single click.
import { useEffect, useRef, useState } from "react";
import { EXAMPLES, type Example } from "../examples";

interface Props {
  onRun: (example: Example) => void;
  disabled: boolean;
}

export function ExamplesMenu({ onRun, disabled }: Props) {
  const [open, setOpen] = useState(false);
  const rootRef = useRef<HTMLDivElement>(null);
  const buttonRef = useRef<HTMLButtonElement>(null);
  const firstItemRef = useRef<HTMLButtonElement>(null);

  useEffect(() => {
    if (!open) return;
    firstItemRef.current?.focus();
    const closeOnOutsideClick = (event: MouseEvent) => {
      if (!rootRef.current?.contains(event.target as Node)) setOpen(false);
    };
    document.addEventListener("mousedown", closeOnOutsideClick);
    return () => document.removeEventListener("mousedown", closeOnOutsideClick);
  }, [open]);

  function close() {
    setOpen(false);
    buttonRef.current?.focus();
  }

  return (
    <div
      className="menu-root"
      ref={rootRef}
      onKeyDown={(event) => {
        if (event.key === "Escape" && open) close();
      }}
    >
      <button
        ref={buttonRef}
        type="button"
        className="button"
        aria-haspopup="menu"
        aria-expanded={open}
        disabled={disabled}
        onClick={() => setOpen((value) => !value)}
      >
        Examples <span aria-hidden="true">▾</span>
      </button>
      {open && (
        <div className="menu" role="menu" aria-label="Examples">
          {EXAMPLES.map((example, i) => (
            <button
              key={example.id}
              ref={i === 0 ? firstItemRef : undefined}
              type="button"
              role="menuitem"
              className="menu-item"
              onClick={() => {
                setOpen(false);
                onRun(example);
              }}
            >
              <span className="menu-item-title">{example.title}</span>
              <span className="menu-item-description">{example.description}</span>
            </button>
          ))}
        </div>
      )}
    </div>
  );
}
