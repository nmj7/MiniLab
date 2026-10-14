// The matrix view: the full contents of one variable as a grid with row and
// column numbers. Large matrices (over 100 elements) are not sent from the
// engine, so for those it explains how to inspect them instead.
import type { MatrixCell, VariableInfo } from "../engine";

interface Props {
  variable: VariableInfo;
  onClose: () => void;
}

/** Integers as-is, other numbers to 4 decimals, matching the command window. */
export function formatCell(cell: MatrixCell): string {
  if (typeof cell === "string") return cell;
  if (Number.isInteger(cell)) return String(cell === 0 ? 0 : cell);
  return cell.toFixed(4);
}

export function MatrixView({ variable, onClose }: Props) {
  const { name, rows, cols, data } = variable;
  return (
    <section className="panel matrix-view" aria-labelledby="matrix-heading">
      <div className="panel-header">
        <h2 id="matrix-heading" className="panel-title">
          {name} <span className="muted">{rows}x{cols}</span>
        </h2>
        <button type="button" className="icon-button" aria-label={`Close ${name}`} onClick={onClose}>
          ×
        </button>
      </div>
      {!data ? (
        <p className="panel-empty">
          {name} is too large to show here. Index into it in the command window, for example{" "}
          <code>{name}(1:5, 1:5)</code>.
        </p>
      ) : rows === 0 || cols === 0 ? (
        <p className="panel-empty">{name} is empty.</p>
      ) : (
        <div className="table-scroll">
          <table className="matrix-grid">
            <thead>
              <tr>
                <th scope="col" aria-label="Row number" />
                {Array.from({ length: cols }, (_, j) => (
                  <th key={j} scope="col">
                    {j + 1}
                  </th>
                ))}
              </tr>
            </thead>
            <tbody>
              {data.map((row, i) => (
                <tr key={i}>
                  <th scope="row">{i + 1}</th>
                  {row.map((cell, j) => (
                    <td key={j}>{formatCell(cell)}</td>
                  ))}
                </tr>
              ))}
            </tbody>
          </table>
        </div>
      )}
    </section>
  );
}
