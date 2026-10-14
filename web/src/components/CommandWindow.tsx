// The command window: a scrolling transcript of commands and their output,
// and an input line with a ">>" prompt. Enter runs the input, Shift+Enter adds
// a line, and Up/Down step through history like a terminal.
import { useEffect, useRef, useState, type KeyboardEvent, type RefObject } from "react";
import { initialCursor, stepBack, stepForward, type HistoryCursor } from "../history/history";

export type TranscriptKind = "input" | "output" | "text" | "warning" | "error" | "notice";

export interface TranscriptEntry {
  id: number;
  kind: TranscriptKind;
  text: string;
}

interface Props {
  transcript: TranscriptEntry[];
  input: string;
  onInputChange: (value: string) => void;
  onSubmit: (source: string) => void;
  history: string[];
  inputRef: RefObject<HTMLTextAreaElement>;
  /** Shown instead of the transcript prompt while the engine loads or if it failed. */
  status: { kind: "loading" } | { kind: "ready" } | { kind: "failed"; message: string };
}

export function CommandWindow({ transcript, input, onInputChange, onSubmit, history, inputRef, status }: Props) {
  const [cursor, setCursor] = useState<HistoryCursor>(initialCursor);
  const scrollRef = useRef<HTMLDivElement>(null);
  const ready = status.kind === "ready";

  useEffect(() => {
    const el = scrollRef.current;
    if (el) el.scrollTop = el.scrollHeight;
  }, [transcript]);

  useEffect(() => {
    if (ready) inputRef.current?.focus();
  }, [ready, inputRef]);

  function handleKeyDown(event: KeyboardEvent<HTMLTextAreaElement>) {
    const el = event.currentTarget;
    if (event.key === "Enter" && !event.shiftKey) {
      event.preventDefault();
      if (!ready) return;
      setCursor(initialCursor);
      onSubmit(input);
      return;
    }
    // Arrows browse history only from the first or last line of the input,
    // so they still move the caret inside a multi-line command.
    const onFirstLine = !input.slice(0, el.selectionStart).includes("\n");
    const onLastLine = !input.slice(el.selectionEnd).includes("\n");
    if (event.key === "ArrowUp" && onFirstLine) {
      event.preventDefault();
      const step = stepBack(history, cursor, input);
      setCursor(step.cursor);
      onInputChange(step.value);
    } else if (event.key === "ArrowDown" && onLastLine && cursor.index !== null) {
      event.preventDefault();
      const step = stepForward(history, cursor, input);
      setCursor(step.cursor);
      onInputChange(step.value);
    }
  }

  // Clicking empty transcript space focuses the input, but not when the user
  // is selecting text to copy.
  function focusInputUnlessSelecting() {
    if (window.getSelection()?.toString()) return;
    inputRef.current?.focus();
  }

  const lineCount = Math.min(8, input.split("\n").length);

  return (
    <section className="command-window" aria-label="Command window">
      <div className="transcript" ref={scrollRef} role="log" aria-live="polite" onClick={focusInputUnlessSelecting}>
        {status.kind === "loading" && (
          <p className="status-message">
            <span className="spinner" aria-hidden="true" /> Loading the MiniLab engine…
          </p>
        )}
        {status.kind === "failed" && (
          <div className="status-message status-failed" role="alert">
            <p>
              <strong>The MiniLab engine could not be loaded.</strong> {status.message}
            </p>
            <button type="button" className="button" onClick={() => window.location.reload()}>
              Reload page
            </button>
          </div>
        )}
        {ready && transcript.length === 0 && (
          <p className="hint">
            Type a command and press Enter, for example <code>A = [1 2; 3 4]</code>, or pick one from Examples.
          </p>
        )}
        {transcript.map((entry) => (
          <TranscriptLine key={entry.id} entry={entry} />
        ))}
      </div>
      <div className="input-row">
        <span className="prompt" aria-hidden="true">
          &gt;&gt;
        </span>
        <textarea
          ref={inputRef}
          className="command-input"
          aria-label="Command input"
          value={input}
          rows={lineCount}
          spellCheck={false}
          autoCapitalize="off"
          autoComplete="off"
          autoCorrect="off"
          autoFocus
          disabled={status.kind === "failed"}
          placeholder={ready ? "" : "Loading…"}
          onChange={(event) => {
            setCursor(initialCursor);
            onInputChange(event.target.value);
          }}
          onKeyDown={handleKeyDown}
        />
      </div>
    </section>
  );
}

function TranscriptLine({ entry }: { entry: TranscriptEntry }) {
  if (entry.kind === "input") {
    return (
      <pre className="line line-input">
        <span className="prompt">&gt;&gt; </span>
        {entry.text}
      </pre>
    );
  }
  return <pre className={`line line-${entry.kind}`}>{entry.text}</pre>;
}
