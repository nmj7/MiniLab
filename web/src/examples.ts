// Preloaded scripts for the Examples menu. Each line runs as its own command,
// exactly as if typed, so the transcript and history show every step.

export interface Example {
  id: string;
  title: string;
  description: string;
  lines: string[];
}

export const EXAMPLES: Example[] = [
  {
    id: "basics",
    title: "Matrix basics",
    description: "Build a matrix, transpose, multiply, make a range",
    lines: ["A = [1 2; 3 4]", "B = A' * A", "A .* A", "v = 1:5"],
  },
  {
    id: "linear-system",
    title: "Solve a linear system",
    description: "Solve A*x = b with the backslash operator",
    lines: [
      "% Solve A*x = b for x",
      "A = [4 -2 1; 3 6 -4; 2 1 8];",
      "b = [12; -25; 32];",
      "x = A \\ b",
      "residual = norm(A*x - b)",
    ],
  },
  {
    id: "rotation",
    title: "Rotate points in 2D",
    description: "Turn a unit square by 45° with a rotation matrix",
    lines: [
      "theta = pi/4;",
      "R = [cos(theta) -sin(theta); sin(theta) cos(theta)]",
      "P = [0 1 1 0 0; 0 0 1 1 0];   % corners of a unit square, closed",
      "Q = R * P",
      "plot(Q(1, :), Q(2, :))",
    ],
  },
  {
    id: "sine",
    title: "Plot a sine wave",
    description: "Sample sin(x) on [0, 2π] and plot it",
    lines: ["x = linspace(0, 2*pi, 200);", "y = sin(x);", "plot(x, y)"],
  },
  {
    id: "dimension-error",
    title: "Dimension error",
    description: "Multiply incompatible matrices and read the error",
    lines: [
      "A = [1 2; 3 4];",
      "B = [1 2 3];",
      "A * B",
      "% The error names both shapes, and the workspace is unchanged",
    ],
  },
];
