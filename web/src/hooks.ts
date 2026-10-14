// Small React hooks for media queries and the light/dark theme.
import { useCallback, useEffect, useState, useSyncExternalStore } from "react";

/** True while the CSS media query matches; updates live. */
export function useMediaQuery(query: string): boolean {
  const subscribe = useCallback(
    (onChange: () => void) => {
      const list = window.matchMedia(query);
      list.addEventListener("change", onChange);
      return () => list.removeEventListener("change", onChange);
    },
    [query],
  );
  return useSyncExternalStore(subscribe, () => window.matchMedia(query).matches, () => false);
}

export type Theme = "light" | "dark";

const THEME_STORAGE_KEY = "minilab.theme";

function readStoredTheme(): Theme | null {
  try {
    const value = window.localStorage.getItem(THEME_STORAGE_KEY);
    return value === "light" || value === "dark" ? value : null;
  } catch {
    return null;
  }
}

/**
 * The page theme. It follows the system setting until the user picks one with
 * toggle(); that choice is remembered in localStorage when available.
 */
export function useTheme(): { theme: Theme; toggle: () => void } {
  const systemDark = useMediaQuery("(prefers-color-scheme: dark)");
  const [choice, setChoice] = useState<Theme | null>(readStoredTheme);
  const theme: Theme = choice ?? (systemDark ? "dark" : "light");

  useEffect(() => {
    const root = document.documentElement;
    if (choice) root.dataset.theme = choice;
    else delete root.dataset.theme;
    try {
      if (choice) window.localStorage.setItem(THEME_STORAGE_KEY, choice);
    } catch {
      // The theme still applies for this visit.
    }
  }, [choice]);

  const toggle = useCallback(() => setChoice(theme === "dark" ? "light" : "dark"), [theme]);
  return { theme, toggle };
}
