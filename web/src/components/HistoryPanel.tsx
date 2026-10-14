// Command history, newest at the bottom. A single click copies a command to
// the input line; a double click runs it again.
import { useEffect, useRef } from "react";

interface Props {
  history: string[];
  onCopy: (command: string) => void;
  onRun: (command: string) => void;
  onClear: () => void;
}

export function HistoryPanel({ history, onCopy, onRun, onClear }: Props) {
  const listRef = useRef<HTMLOListElement>(null);

  useEffect(() => {
    const el = listRef.current;
    if (el) el.scrollTop = el.scrollHeight;
  }, [history]);

  return (
    <section className="panel history-panel" aria-labelledby="history-heading">
      <div className="panel-header">
        <h2 id="history-heading" className="panel-title">
          History
        </h2>
        {history.length > 0 && (
          <button type="button" className="text-button" onClick={onClear}>
            Clear
          </button>
        )}
      </div>
      {history.length === 0 ? (
        <p className="panel-empty">Commands you run appear here.</p>
      ) : (
        <ol className="history-list" ref={listRef}>
          {history.map((command, i) => (
            <li key={i}>
              <button
                type="button"
                className="history-item"
                title="Click to edit, double-click to run"
                onClick={() => onCopy(command)}
                onDoubleClick={() => onRun(command)}
              >
                {command}
              </button>
            </li>
          ))}
        </ol>
      )}
      <p className="panel-footnote">Click to edit · double-click to run</p>
    </section>
  );
}
