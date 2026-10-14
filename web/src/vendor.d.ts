// Minimal types for the Plotly packages, which ship without TypeScript types.
declare module "plotly.js-basic-dist-min" {
  const Plotly: unknown;
  export default Plotly;
}

declare module "react-plotly.js/factory" {
  import type { ComponentType, CSSProperties } from "react";

  export interface PlotParams {
    data: object[];
    layout?: object;
    config?: object;
    style?: CSSProperties;
    className?: string;
    useResizeHandler?: boolean;
  }

  export default function createPlotlyComponent(plotly: unknown): ComponentType<PlotParams>;
}
