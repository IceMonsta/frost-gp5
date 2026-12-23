// A dropped file for the 48 kHz firmware (native.html and the editor's library): what it is, and its conversion off the
// page's main thread.
import { cleanName } from './files.js?v=1.18.19';

const MOST_BYTES = 20e6;
let nextId = 0;
/** { id, kind: 'nam' | 'cab' | '', file, name, slot, state: 'converting' | 'ready' | 'failed', note, warn, data } */
export async function convertFile(file, changed) {
  const kind = /\.nam$/i.test(file.name) ? 'nam' : /\.wav$/i.test(file.name) ? 'cab' : '';
  const item = { id: nextId++, kind, file: file.name, name: cleanName(file.name.replace(/\.[^.]+$/, '')), slot: 0, state: 'converting', note: 'Converting…' };
  const failed = note => Object.assign(item, { state: 'failed', note });
  if (!kind) return failed('Only .nam captures and .wav cabinets can be loaded.');
  if (file.size > MOST_BYTES) return failed('This file is too large for a capture or a cabinet.');
  let bytes;
  try { bytes = new Uint8Array(await file.arrayBuffer()); } catch { return failed('This file could not be read.'); }
  const worker = new Worker(new URL('./worker.js?v=1.18.19', import.meta.url), { type: 'module' });
  const done = result => {
    worker.terminate();
    if (result.error) failed(result.error);
    else {
      item.state = 'ready'; item.data = result.file;
      if (result.kept !== undefined) {
        const percent = Math.floor(result.kept * 100);
        item.warn = percent < 90;
        item.note = `Keeps ${percent}% of the cabinet's energy in the 10.7 ms the pedal plays.` + (item.warn ? ' It can sound different from the full file.' : '');
      } else item.note = 'Converted. Its level is matched to the other captures.';
    }
    changed(item);
  };
  worker.onmessage = e => done(e.data);
  worker.onerror = () => done({ error: 'The converter could not start. Reload the page and try again.' });
  worker.postMessage({ kind, name: item.name, bytes }, [bytes.buffer]);
  return item;
}
