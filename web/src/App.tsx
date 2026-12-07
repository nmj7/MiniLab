// The MiniLab workspace: history on the left, the command window in the
// centre (with the plot panel below it once something is plotted), and the
// workspace with its matrix view on the right. Under 900px wide the side
// panels collapse into tabs above the command window.
import { Suspense, lazy, useCallback, useEffect, useRef, useState } from "react";
import { CommandWindow, type TranscriptEntry, type TranscriptKind } from "./components/CommandWindow";
import { Corgi } from "./components/Corgi";
import { ExamplesMenu } from "./components/ExamplesMenu";
import { HistoryPanel } from "./components/HistoryPanel";
import { MatrixView } from "./components/MatrixView";
import { WorkspacePanel } from "./components/WorkspacePanel";
import { loadEngine, type Engine, type PlotData, type VariableInfo } from "./engine";
import type { Example } from "./examples";
import { addToHistory, loadHistory, saveHistory, type StorageLike } from "./history/history";
import { useMediaQuery, useTheme } from "./hooks";

const PlotPanel = lazy(() => import("./components/PlotPanel"));

const MAX_TRANSCRIPT = 2000;

type EngineStatus =
  | { kind: "loading" }
  | { kind: "ready"; engine: Engine }
  | { kind: "failed"; message: string };

type SideTab = "history" | "workspace";

/** localStorage, or undefined when the browser blocks it. */
function browserStorage(): StorageLike | undefined {
  try {
    return window.localStorage;
  } catch {
    return undefined;
  }
}

export default function App() {
  const [status, setStatus] = useState<EngineStatus>({ kind: "loading" });
  const [transcript, setTranscript] = useState<TranscriptEntry[]>([]);
  const [history, setHistory] = useState<string[]>(() => loadHistory(browserStorage()));
  const [variables, setVariables] = useState<VariableInfo[]>([]);
  const [selected, setSelected] = useState<string | null>(null);
  const [plot, setPlot] = useState<PlotData | null>(null);
  const [input, setInput] = useState("");
  const [sideTab, setSideTab] = useState<SideTab | null>(null);
  const inputRef = useRef<HTMLTextAreaElement>(null);
  const nextId = useRef(0);
  const { theme, toggle: toggleTheme } = useTheme();
  const narrow = useMediaQuery("(max-width: 899px)");

  useEffect(() => {
    loadEngine()
      .then((engine) => {
        setStatus({ kind: "ready", engine });
        setVariables(engine.variables());
      })
      .catch((error: unknown) => {
        const message = error instanceof Error ? error.message : String(error);
        setStatus({ kind: "failed", message: `${message}. Check your connection and reload the page.` });
      });
  }, []);

  useEffect(() => saveHistory(browserStorage(), history), [history]);

  const append = useCallback((entries: { kind: TranscriptKind; text: string }[]) => {
    setTranscript((current) => {
      const next = [...current, ...entries.map((e) => ({ ...e, id: nextId.current++ }))];
      return next.length > MAX_TRANSCRIPT ? next.slice(next.length - MAX_TRANSCRIPT) : next;
    });
  }, []);

  const runCommand = useCallback(
    (source: string) => {
      if (status.kind !== "ready" || source.trim() === "") return;
      setHistory((current) => addToHistory(current, source));

      // clc clears the transcript only; it never reaches the engine.
      if (source.trim() === "clc") {
        setTranscript([]);
        return;
      }

      const { engine } = status;
      const result = engine.evaluate(source);
      append([
        { kind: "input", text: source },
        ...result.warnings.map((text) => ({ kind: "warning" as const, text })),
        ...result.outputs.map((o) => ({ kind: o.kind === "text" ? ("text" as const) : ("output" as const), text: o.text })),
        ...(result.error ? [{ kind: "error" as const, text: result.error }] : []),
      ]);
      if (result.plot) setPlot(result.plot);
      const vars = engine.variables();
      setVariables(vars);
      setSelected((name) => (name && vars.some((v) => v.name === name) ? name : null));
    },
    [status, append],
  );

  function submit(source: string) {
    runCommand(source);
    setInput("");
  }

  function runExample(example: Example) {
    append([{ kind: "notice", text: `Running example: ${example.title}` }]);
    for (const line of example.lines) runCommand(line);
    inputRef.current?.focus();
  }

  function clearWorkspace() {
    if (status.kind !== "ready") return;
    status.engine.clear();
    setVariables([]);
    setSelected(null);
    append([{ kind: "notice", text: "Workspace cleared." }]);
    inputRef.current?.focus();
  }

  /** Inserts text at the caret in the command input and focuses it. */
  function insertIntoInput(text: string) {
    const el = inputRef.current;
    const start = el?.selectionStart ?? input.length;
    const end = el?.selectionEnd ?? input.length;
    setInput(input.slice(0, start) + text + input.slice(end));
    requestAnimationFrame(() => {
      el?.focus();
      el?.setSelectionRange(start + text.length, start + text.length);
    });
  }

  function copyToInput(command: string) {
    setInput(command);
    requestAnimationFrame(() => inputRef.current?.focus());
  }

  const selectedVariable = variables.find((v) => v.name === selected);
  const engineReady = status.kind === "ready";

  const historyPanel = (
    <HistoryPanel history={history} onCopy={copyToInput} onRun={runCommand} onClear={() => setHistory([])} />
  );
  const workspaceColumn = (
    <>
      <WorkspacePanel variables={variables} selected={selected} onSelect={setSelected} onInsert={insertIntoInput} />
      {selectedVariable && <MatrixView variable={selectedVariable} onClose={() => setSelected(null)} />}
    </>
  );

  return (
    <div className="app">
      <header className="app-header">
        <div className="brand">
          <svg className="brand-mark" viewBox="0 0 24 24" aria-hidden="true">
            <path d="M5 4H3v16h2M19 4h2v16h-2" fill="none" stroke="currentColor" strokeWidth="2" />
            <circle cx="9" cy="9" r="1.6" fill="currentColor" />
            <circle cx="15" cy="9" r="1.6" fill="currentColor" />
            <circle cx="9" cy="15" r="1.6" fill="currentColor" />
            <circle cx="15" cy="15" r="1.6" fill="currentColor" />
          </svg>
          <h1>MiniLab</h1>
        </div>
        {!narrow && <Corgi />}
        <div className="header-actions">
          <ExamplesMenu onRun={runExample} disabled={!engineReady} />
          <button
            type="button"
            className="button"
            onClick={clearWorkspace}
            disabled={!engineReady}
            aria-label="Clear workspace"
          >
            {narrow ? "Clear" : "Clear workspace"}
          </button>
          <button
            type="button"
            className="button"
            onClick={toggleTheme}
            aria-label={`Switch to ${theme === "dark" ? "light" : "dark"} theme`}
          >
            {theme === "dark" ? "Light" : "Dark"}
          </button>
        </div>
      </header>

      {narrow && (
        <nav className="side-tabs" aria-label="Panels">
          {(["workspace", "history"] as const).map((tab) => (
            <button
              key={tab}
              type="button"
              className="tab"
              aria-pressed={sideTab === tab}
              onClick={() => setSideTab((current) => (current === tab ? null : tab))}
            >
              {tab === "workspace" ? `Workspace (${variables.length})` : "History"}
            </button>
          ))}
        </nav>
      )}

      <main className="layout">
        {!narrow && <aside className="column column-left">{historyPanel}</aside>}

        <div className="column column-center">
          {narrow && sideTab && (
            <div className="side-tab-panel">{sideTab === "history" ? historyPanel : workspaceColumn}</div>
          )}
          <CommandWindow
            transcript={transcript}
            input={input}
            onInputChange={setInput}
            onSubmit={submit}
            history={history}
            inputRef={inputRef}
            status={status.kind === "failed" ? status : { kind: status.kind }}
          />
          {plot && (
            <Suspense fallback={<section className="panel plot-panel">Loading plot…</section>}>
              <PlotPanel plot={plot} theme={theme} onClose={() => setPlot(null)} />
            </Suspense>
          )}
        </div>

        {!narrow && <aside className="column column-right">{workspaceColumn}</aside>}
      </main>
    </div>
  );
}
