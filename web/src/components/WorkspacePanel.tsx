// The workspace: one row per variable with its name, size and a short value
// preview. Clicking a row opens it in the matrix view; clicking the name
// inserts it into the command input instead.
import type { KeyboardEvent } from "react";
import type { VariableInfo } from "../engine";

interface Props {
  variables: VariableInfo[];
  selected: string | null;
  onSelect: (name: string) => void;
  onInsert: (name: string) => void;
}

export function WorkspacePanel({ variables, selected, onSelect, onInsert }: Props) {
  function handleRowKey(event: KeyboardEvent<HTMLTableRowElement>, name: string) {
    if (event.target !== event.currentTarget) return;  // keys on the name button act on the button
    if (event.key === "Enter" || event.key === " ") {
      event.preventDefault();
      onSelect(name);
    }
  }

  return (
    <section className="panel workspace-panel" aria-labelledby="workspace-heading">
      <h2 id="workspace-heading" className="panel-title">
        Workspace
      </h2>
      {variables.length === 0 ? (
        <p className="panel-empty">No variables yet.</p>
      ) : (
        <div className="table-scroll">
          <table className="workspace-table">
            <thead>
              <tr>
                <th scope="col">Name</th>
                <th scope="col">Size</th>
                <th scope="col">Value</th>
              </tr>
            </thead>
            <tbody>
              {variables.map((v) => (
                <tr
                  key={v.name}
                  className={v.name === selected ? "selected" : undefined}
                  tabIndex={0}
                  aria-label={`${v.name}, ${v.rows}x${v.cols}. Press Enter to view.`}
                  data-testid={`variable-${v.name}`}
                  onClick={() => onSelect(v.name)}
                  onKeyDown={(event) => handleRowKey(event, v.name)}
                >
                  <td>
                    <button
                      type="button"
                      className="name-button"
                      title={`Insert ${v.name} into the command`}
                      onClick={(event) => {
                        event.stopPropagation();
                        onInsert(v.name);
                      }}
                    >
                      {v.name}
                    </button>
                  </td>
                  <td className="size-cell">
                    {v.rows}x{v.cols}
                  </td>
                  <td className="value-cell" title={v.preview}>
                    {v.preview}
                  </td>
                </tr>
              ))}
            </tbody>
          </table>
        </div>
      )}
    </section>
  );
}
