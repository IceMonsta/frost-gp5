// Converts one file off the page's main thread: { kind, name, bytes } -> { file, kept?, levelDb? } or { error }.
import { convertNam } from './nam.js?v=1.18.19';
import { convertCab } from './cab.js?v=1.18.19';

self.onmessage = ({ data: { kind, name, bytes } }) => {
  try {
    if (kind === 'cab') return self.postMessage(convertCab(bytes));
    const { blob, levelDb } = convertNam(new TextDecoder().decode(bytes), name);
    self.postMessage({ file: blob, levelDb });
  } catch (error) { self.postMessage({ error: error.message || String(error) }); }
};
