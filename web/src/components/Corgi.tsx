// A small corgi that walks back and forth across the empty part of the header,
// stopping now and then to tell a C++ or MATLAB fact in a speech bubble.
// Clicking it shows the next fact. With reduced motion turned on it stays put
// and only talks when clicked.
import { useEffect, useRef, useState } from "react";
import { FACTS, factAt } from "../facts";
import { useMediaQuery } from "../hooks";

const CORGI_WIDTH = 52;
const SPEED = 38; // px per second
const TALK_MS = 7000;

function randomBetween(min: number, max: number): number {
  return min + Math.random() * (max - min);
}

export function Corgi() {
  const reducedMotion = useMediaQuery("(prefers-reduced-motion: reduce)");
  const trackRef = useRef<HTMLDivElement>(null);
  const dogRef = useRef<HTMLDivElement>(null);
  const x = useRef(0);
  const direction = useRef<1 | -1>(1);
  const walkUntil = useRef(0);
  const [talking, setTalking] = useState(false);
  const [factIndex, setFactIndex] = useState(() => Math.floor(Math.random() * FACTS.length));
  const [facingLeft, setFacingLeft] = useState(false);
  const [bubbleX, setBubbleX] = useState(0);

  function say(index: number) {
    setFactIndex(index);
    setBubbleX(x.current + CORGI_WIDTH / 2);
    setTalking(true);
  }

  // Walking: move a little every frame unless talking, turning at either edge.
  useEffect(() => {
    if (reducedMotion || talking) return;
    walkUntil.current = performance.now() + randomBetween(5000, 9000);
    let last = performance.now();
    let frame = requestAnimationFrame(function step(now) {
      const track = trackRef.current;
      const dog = dogRef.current;
      if (track && dog) {
        const maxX = Math.max(0, track.clientWidth - CORGI_WIDTH);
        x.current += direction.current * SPEED * ((now - last) / 1000);
        if (x.current >= maxX) {
          x.current = maxX;
          direction.current = -1;
          setFacingLeft(true);
        } else if (x.current <= 0) {
          x.current = 0;
          direction.current = 1;
          setFacingLeft(false);
        }
        dog.style.transform = `translateX(${x.current}px)`;
      }
      last = now;
      if (now >= walkUntil.current) {
        setBubbleX(x.current + CORGI_WIDTH / 2);
        setFactIndex((i) => i + 1);
        setTalking(true);
        return;
      }
      frame = requestAnimationFrame(step);
    });
    return () => cancelAnimationFrame(frame);
  }, [reducedMotion, talking]);

  // Talking: hide the bubble after a while, then walk on.
  useEffect(() => {
    if (!talking) return;
    const timer = window.setTimeout(() => setTalking(false), TALK_MS);
    return () => window.clearTimeout(timer);
  }, [talking, factIndex]);

  const fact = factAt(factIndex);

  return (
    <div className="corgi-track" ref={trackRef}>
      <div className="corgi" ref={dogRef}>
        <button
          type="button"
          className={`corgi-button${talking || reducedMotion ? "" : " walking"}${facingLeft ? " facing-left" : ""}`}
          onClick={() => say(talking ? factIndex + 1 : factIndex)}
          aria-label="Corgi: tell me a C++ or MATLAB fact"
          title="Click for a fact"
        >
          <CorgiSvg />
        </button>
      </div>
      {talking && (
        <div className="corgi-bubble" style={{ left: bubbleX }} role="status">
          <span className="corgi-topic">{fact.topic}</span> {fact.text}
        </div>
      )}
    </div>
  );
}

/** An original side-view corgi, facing right. Legs swing while walking. */
function CorgiSvg() {
  const fur = "#e08a3c";
  const white = "#fff8ef";
  const dark = "#2b1d14";
  return (
    <svg viewBox="0 0 64 44" width={CORGI_WIDTH} height={36} aria-hidden="true">
      {/* back legs */}
      <g className="leg leg-a">
        <rect x="15" y="28" width="5" height="11" rx="2.5" fill={fur} />
        <rect x="15" y="36" width="5" height="3.5" rx="1.5" fill={white} />
      </g>
      <g className="leg leg-b">
        <rect x="21" y="28" width="5" height="11" rx="2.5" fill={fur} />
        <rect x="21" y="36" width="5" height="3.5" rx="1.5" fill={white} />
      </g>
      {/* front legs */}
      <g className="leg leg-b">
        <rect x="38" y="28" width="5" height="11" rx="2.5" fill={fur} />
        <rect x="38" y="36" width="5" height="3.5" rx="1.5" fill={white} />
      </g>
      <g className="leg leg-a">
        <rect x="44" y="28" width="5" height="11" rx="2.5" fill={fur} />
        <rect x="44" y="36" width="5" height="3.5" rx="1.5" fill={white} />
      </g>
      {/* tail nub, body, belly */}
      <circle cx="11" cy="20" r="3.5" fill={fur} />
      <ellipse cx="30" cy="24" rx="19" ry="9" fill={fur} />
      <ellipse cx="31" cy="29" rx="13" ry="4" fill={white} />
      {/* chest and head */}
      <ellipse cx="46" cy="25" rx="5.5" ry="7" fill={white} />
      <polygon points="44,11 46,1 51,9" fill={fur} />
      <polygon points="50,9 55,1 56,11" fill={fur} />
      <polygon points="46,9 47,4 49.5,9" fill="#f2b8a0" />
      <polygon points="52,9 54.5,4 54.5,10" fill="#f2b8a0" />
      <circle cx="50" cy="16" r="8" fill={fur} />
      <ellipse cx="56.5" cy="19" rx="5.5" ry="3.6" fill={white} />
      <circle cx="61.3" cy="18" r="1.4" fill={dark} />
      <circle cx="52.5" cy="14" r="1.3" fill={dark} />
      <path d="M56 21.5q2 1.5 4 0" fill="none" stroke={dark} strokeWidth="0.9" strokeLinecap="round" />
    </svg>
  );
}
