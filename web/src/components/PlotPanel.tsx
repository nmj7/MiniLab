// Renders plot(x, y) output as a line chart with Plotly, with zoom and hover.
// Loaded lazily by App, so Plotly is only downloaded once something is plotted.
import Plotly from "plotly.js-basic-dist-min";
import createPlotlyComponent from "react-plotly.js/factory";
import type { PlotData } from "../engine";
import type { Theme } from "../hooks";

const Plot = createPlotlyComponent(Plotly);

interface Props {
  plot: PlotData;
  theme: Theme;
  onClose: () => void;
}

const COLORS: Record<Theme, { text: string; grid: string; line: string }> = {
  light: { text: "#3b4552", grid: "#e3e7ec", line: "#0f766e" },
  dark: { text: "#c4ccd6", grid: "#2a323d", line: "#2dd4bf" },
};

export default function PlotPanel({ plot, theme, onClose }: Props) {
  const colors = COLORS[theme];
  const axis = { gridcolor: colors.grid, zerolinecolor: colors.grid, linecolor: colors.grid };
  return (
    <section className="panel plot-panel" aria-labelledby="plot-heading">
      <div className="panel-header">
        <h2 id="plot-heading" className="panel-title">
          Plot <span className="muted">{plot.x.length} points</span>
        </h2>
        <button type="button" className="icon-button" aria-label="Close plot" onClick={onClose}>
          ×
        </button>
      </div>
      <div className="plot-area">
        <Plot
          data={[
            {
              x: plot.x,
              y: plot.y,
              type: "scatter",
              mode: plot.x.length <= 30 ? "lines+markers" : "lines",
              line: { color: colors.line, width: 2 },
              marker: { color: colors.line, size: 6 },
              hovertemplate: "x = %{x:.4f}<br>y = %{y:.4f}<extra></extra>",
            },
          ]}
          layout={{
            autosize: true,
            margin: { l: 48, r: 16, t: 12, b: 36 },
            paper_bgcolor: "rgba(0,0,0,0)",
            plot_bgcolor: "rgba(0,0,0,0)",
            font: { color: colors.text, family: "system-ui, sans-serif", size: 12 },
            xaxis: axis,
            yaxis: axis,
          }}
          config={{ displaylogo: false, responsive: true }}
          style={{ width: "100%", height: "100%" }}
          useResizeHandler
        />
      </div>
    </section>
  );
}
