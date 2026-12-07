// A small corgi that walks back and forth across the empty part of the header,
// stopping now and then to tell a C++ or MATLAB fact in a speech bubble.
// Clicking it shows the next fact. With reduced motion turned on it stays put
// and only talks when clicked.
import { useEffect, useRef, useState } from "react";
import { FACTS, factAt } from "../facts";
import { useMediaQuery } from "../hooks";

const CORGI_WIDTH = 58;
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

/** An original side-view corgi, facing right: round body, short legs. Legs swing and it waddles while walking. */
function CorgiSvg() {
  const fur = "#e08a3c";
  const white = "#fff8ef";
  const dark = "#2b1d14";
  return (
    <svg viewBox="0 0 64 44" width={CORGI_WIDTH} height={40} aria-hidden="true">
      {/* stubby back legs */}
      <g className="leg leg-a">
        <rect x="13" y="33" width="6.5" height="8" rx="3" fill={fur} />
        <rect x="13" y="38.5" width="6.5" height="3" rx="1.5" fill={white} />
      </g>
      <g className="leg leg-b">
        <rect x="21" y="33" width="6.5" height="8" rx="3" fill={fur} />
        <rect x="21" y="38.5" width="6.5" height="3" rx="1.5" fill={white} />
      </g>
      {/* stubby front legs */}
      <g className="leg leg-b">
        <rect x="36" y="33" width="6.5" height="8" rx="3" fill={fur} />
        <rect x="36" y="38.5" width="6.5" height="3" rx="1.5" fill={white} />
      </g>
      <g className="leg leg-a">
        <rect x="43" y="33" width="6.5" height="8" rx="3" fill={fur} />
        <rect x="43" y="38.5" width="6.5" height="3" rx="1.5" fill={white} />
      </g>
      {/* fluffy tail nub, round loaf of a body, big white belly */}
      <circle cx="8.5" cy="21" r="4.5" fill={fur} />
      <circle cx="7.5" cy="20" r="2" fill={white} />
      <ellipse cx="30" cy="25" rx="22" ry="13" fill={fur} />
      <ellipse cx="30" cy="32.5" rx="16" ry="5.5" fill={white} />
      {/* fluffy chest and head */}
      <ellipse cx="47" cy="27" rx="7" ry="8.5" fill={white} />
      <polygon points="44,11 46,0.5 52,7" fill={fur} />
      <polygon points="51,7 57,0.5 58.5,11" fill={fur} />
      <polygon points="46,8.5 47,3.5 50,7.5" fill="#f2b8a0" />
      <polygon points="53,7.5 56,3.5 56.5,9" fill="#f2b8a0" />
      <circle cx="51" cy="15" r="9.5" fill={fur} />
      <ellipse cx="57.5" cy="18.5" rx="5.8" ry="4" fill={white} />
      <circle cx="62" cy="17.2" r="1.5" fill={dark} />
      <circle cx="53.5" cy="13" r="1.4" fill={dark} />
      <circle cx="53.9" cy="12.6" r="0.45" fill={white} />
      <circle cx="51.5" cy="18.8" r="1.7" fill="#f2a08a" opacity="0.6" />
      <path d="M56.5 21q2 1.6 4 0" fill="none" stroke={dark} strokeWidth="0.9" strokeLinecap="round" />
    </svg>
  );
}
