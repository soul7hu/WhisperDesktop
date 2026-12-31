// Transcript editor harness (audit F31): runs the page's embedded script headlessly
// and exercises TranscriptEditorCore. Run: node Tools/editor-harness.mjs
import fs from 'node:fs';
import vm from 'node:vm';

const html = fs.readFileSync(new URL('../Examples/WhisperDesktop/TranscriptEditor.html', import.meta.url), 'utf8');
const script = html.match(/<script>([\s\S]*?)<\/script>/)[1];

function makeEl(tag = 'div') {
  const classes = new Set();
  const el = {
    tagName: tag.toUpperCase(), children: [], style: {}, dataset: {},
    value: '', textContent: '', checked: false, selectionStart: 0, className: '',
    _ls: {}, _focused: false, _scrolled: false,
    classList: {
      add: (...cs) => cs.forEach(c => classes.add(c)),
      remove: (...cs) => cs.forEach(c => classes.delete(c)),
      toggle: (c, force) => { if (force === undefined) { classes.has(c) ? classes.delete(c) : classes.add(c); } else if (force) classes.add(c); else classes.delete(c); },
      contains: (c) => classes.has(c),
    },
    appendChild(c) { this.children.push(c); return c; },
    append(...cs) { this.children.push(...cs); },
    replaceChildren() { this.children = []; },
    setAttribute() {}, getAttribute() { return null; },
    addEventListener(type, fn) { (this._ls[type] ||= []).push(fn); },
    removeEventListener() {}, dispatchEvent() { return true; },
    _fire(type, ev = {}) { for (const fn of this._ls[type] || []) fn(ev); },
    focus() { this._focused = true; }, scrollIntoView() { this._scrolled = true; }, select() {}, remove() {}, closest() { return null; }, pause() {}, play() {},
    setSelectionRange() {},
    querySelectorAll(sel) {
      if (!String(sel).includes('checkbox')) return [];
      const out = [];
      const walk = (n) => { for (const ch of n.children || []) { if (ch.tagName === 'INPUT' && ch.type === 'checkbox' && (!sel.includes(':checked') || ch.checked)) out.push(ch); walk(ch); } };
      walk(this);
      return out;
    },
    querySelector() { return null; },
  };
  return el;
}
const byId = new Map();
const webviewHandlers = [];
const sandboxWindow = {
  chrome: { webview: { addEventListener: (t, f) => webviewHandlers.push(f), postMessage: () => {} } },
  addEventListener() {}, scrollTo() {},
};
const sandbox = {
  window: sandboxWindow,
  document: {
    getElementById: (id) => { if (!byId.has(id)) byId.set(id, makeEl(id === 'content' ? 'div' : 'div')); return byId.get(id); },
    createElement: (t) => makeEl(t),
    createDocumentFragment: () => makeEl('fragment'),
    _handlers: {},
    addEventListener(type, fn) { (this._handlers[type] ||= []).push(fn); },
    body: makeEl('body'),
    activeElement: null,
  },
  navigator: {},
  confirm: () => sandbox.__confirm === true,
  fetch: async () => { throw new Error('offline in tests'); },
  Event, console, setTimeout, clearTimeout,
};
sandbox.window.navigator = sandbox.navigator;
vm.createContext(sandbox);
vm.runInContext(script, sandbox);
const C = sandbox.window.TranscriptEditorCore;
if (!C) { console.error('FAIL: TranscriptEditorCore not exposed'); process.exit(1); }

let pass = 0, fail = 0;
function check(name, cond, extra = '') {
  if (cond) { pass++; console.log('PASS  ' + name); }
  else { fail++; console.log('FAIL  ' + name + (extra ? ' :: ' + extra : '')); }
}
function eq(name, got, want) { check(name, got === want, 'got=' + JSON.stringify(got) + ' want=' + JSON.stringify(want)); }

/* ---------- parse ---------- */
const SRT = [
  '1', '00:00:01,000 --> 00:00:03,000', 'Hello configش را اجرا کن tunnelو باز است', '',
  '2', '00:00:02,500 --> 00:00:03,000', 'این این این تست ؟', '',
  '3', '00:00:03,000 --> 00:00:03,700', 'کت روی لینوکس اجرا می شود ١٢٣', '',
  '4', '00:00:04,000 --> 00:00:09,000', 'This is a very long subtitle line that definitely exceeds eighty four characters in length for splitting', '',
  '5', '00:00:09,500 --> 00:00:11,000', 'این این این تست ؟', '',
  '6', '00:00:11,000 --> 00:00:11,000', 'zero length cue text here ok', '',
  '7', '00:00:11,500 --> 00:00:13,000', 'zero length cue text here ok', '',
].join('\r\n') + '\r\n';

const model = C.parse(SRT, 'srt');
eq('parse: cue count', model.cues.length, 7);
eq('parse: cue1 t0', model.cues[0].t0, 1000);
eq('parse: cue1 t1', model.cues[0].t1, 3000);
eq('parse: cue6 zero-length t0==t1', model.cues[5].t0 === model.cues[5].t1, true);
eq('parse: eol is CRLF', model.eol, '\r\n');

eq('parseTimingMs short form', C.parseTimingMs('01:02,500 --> 01:03,000').t0, 62500);
eq('fmtSrt', C.fmtSrt(3723500), '01:02:03,500');
eq('fmtVtt', C.fmtVtt(3723500), '01:02:03.500');

/* ---------- Persian normalizer ---------- */
const normIn = 'configش را با لینوکس اجرا کن، tunnelو و featureها آماده است؟ می روم ١٢٣ test يک كتاب مدرسة';
const normOut = C.normalizePersianText(normIn);
check('normalizer: configش letter preserved (F15)', normOut.includes('config ش را'), normOut);
check('normalizer: tunnelو conjunction gets a real space (audit2 L1)', normOut.includes('tunnel و') && !normOut.includes('tunnel\u200cو'), normOut);
check('normalizer: featureها gets half-space (F15)', normOut.includes('feature\u200cها'), normOut);
check('normalizer: ي->ی and ك->ک', normOut.includes('یک کتاب'), normOut);
check('normalizer: ة->ه', normOut.includes('مدرسه'), normOut);
check('normalizer: Arabic digits -> Persian', normOut.includes('۱۲۳'), normOut);
check('normalizer: می روم -> می‌روم (ZWNJ)', normOut.includes('می\u200cروم'), normOut);
check('normalizer: latin test untouched', normOut.includes('test'), normOut);
const commaOut = C.normalizePersianText('سلام, دنیا ؟');
check('normalizer: comma -> ، in RTL', commaOut.includes('سلام،'), commaOut);
check('normalizer: space before ؟ removed', !commaOut.includes(' ؟'), commaOut);

/* ---------- offline punctuation cleanup ---------- */
eq('cleanup: spaces before punct', C.cleanPunctuationText('hello , world !  wow !!'), 'hello, world! wow!');
check('cleanup: 4+ dots -> ellipsis', C.cleanPunctuationText('wait.... ok').includes('wait... ok'));

/* ---------- glossary ---------- */
const g = C.parseGlossary('کت = Cat\nلینوکس | لینوکس‌ = Linux\n# comment\nکت = Dog\nbadline-without-equals');
eq('glossary: rules count (conflict line dropped as rule)', g.rules.length, 2);
eq('glossary: conflicts counted', g.conflicts, 1);
eq('glossary: skipped counted', g.skipped, 1);
const applied = C.applyGlossaryToText('کت روی لینوکس اجرا می شود؛ کتاب میکت', g.rules);
eq('glossary: token-aware apply', applied.text, 'Cat روی Linux اجرا می شود؛ کتاب میکت');
eq('glossary: replacement count', applied.count, 2);
const tidy = C.tidyGlossaryText('a = A\n\na = A\n b = B \n');
eq('glossary tidy dedupes', tidy.text, 'a = A\nb = B');
eq('glossary tidy removed count', tidy.removed, 1);

/* ---------- repeats ---------- */
const reps = C.findRepeatsInCues(model.cues);
check('repeats: word run found (cue2)', reps.some(r => r.index === 1 && r.kind === 'word'), JSON.stringify(reps));
check('repeats: same-as-previous found (cue7)', reps.some(r => r.index === 6 && r.kind === 'same'), JSON.stringify(reps));
const cleaned = C.cleanRepeatsInText('این این این تست آآآ hello hello hello end');
eq('repeats clean: word runs + letter runs', cleaned.text, 'این تست آ hello end');
check('repeats clean: changed flagged', cleaned.changed > 0);

/* ---------- timing analysis + fixes ---------- */
const findings = C.analyzeTimings(model.cues, 'srt');
check('timings: overlap cue1 found', findings.some(f => f.index === 0 && f.kind === 'overlap'), JSON.stringify(findings));
check('timings: cue2 is 500ms with no room (short-stuck)', findings.some(f => f.index === 1 && f.kind === 'short-stuck'), JSON.stringify(findings));
check('timings: short cue3 found', findings.some(f => f.index === 2 && f.kind === 'short'), JSON.stringify(findings));
check('timings: zero cue6 found', findings.some(f => f.index === 5 && f.kind === 'short'), JSON.stringify(findings));
const appliedFixes = C.applyTimingFindings(model.cues, findings);
check('timings: fixes applied', appliedFixes >= 3, 'applied=' + appliedFixes);
eq('timings: cue1 clamped to next start', model.cues[0].t1, 2500);
eq('timings: cue2 extended to next start (cap)', model.cues[1].t1, 3000);
eq('timings: cue6 zero extended to cap (next start)', model.cues[5].t1, 11500);
const after = C.analyzeTimings(model.cues, 'srt');
check('timings: only unfixable findings remain (short-stuck/long)', after.every(f => f.kind === 'short-stuck' || f.kind === 'long') && after.length >= 2, JSON.stringify(after));

/* ---------- auto-split ---------- */
const m2 = C.parse(SRT, 'srt');
const splits = C.autoSplitCues(m2.cues, null);
check('autosplit: long cue split into two', splits >= 1 && m2.cues.length === 8, 'splits=' + splits + ' cues=' + m2.cues.length);
const longIdx = m2.cues.findIndex(c => c.text.startsWith('This is a very long'));
check('autosplit: first half <=84/line', C.needsSplit(m2.cues[longIdx].text) === false, m2.cues[longIdx].text);
check('autosplit: second half <=84/line', C.needsSplit(m2.cues[longIdx + 1].text) === false, m2.cues[longIdx + 1].text);
eq('autosplit: shared boundary time', m2.cues[longIdx].t1, m2.cues[longIdx + 1].t0);
eq('autosplit: span start preserved', m2.cues[longIdx].t0, 4000);
eq('autosplit: span end preserved', m2.cues[longIdx + 1].t1, 9000);
check('autosplit: joined text preserved', (m2.cues[longIdx].text + ' ' + m2.cues[longIdx + 1].text).includes('for splitting'));
const wordy = [{ id: 99, start: 0, end: 0, label: '', original: 'x'.repeat(100), text: 'x'.repeat(100), t0: 0, t1: 2000, prefix: '' }];
eq('autosplit: single long word untouched', C.autoSplitCues(wordy, null), 0);

/* ---------- auto-split with silent points (host-supplied) ---------- */
const longWords = Array.from({length:12}, (_,k) => String.fromCharCode(97+k).repeat(10)).join(' ');
const mkCue = (t0,t1,text) => ({ id: 7, start: 0, end: 0, label: '', original: text, text, t0, t1, prefix: '' });
// 1. a quiet moment inside the window pulls the cut to it
const sc1 = [mkCue(0, 10000, longWords)];
eq('silent: one split', C.autoSplitCues(sc1, null, [6600]), 1);
eq('silent: boundary at the quiet moment', sc1[0].t1, 6600);
eq('silent: second half starts at quiet moment', sc1[1].t0, 6600);
check('silent: both halves within limit', !C.needsSplit(sc1[0].text) && !C.needsSplit(sc1[1].text), sc1[0].text.length + '/' + sc1[1].text.length);
check('silent: text preserved', (sc1[0].text + ' ' + sc1[1].text) === longWords);
// 2. no points in the window -> proportional fallback
const sc2 = [mkCue(0, 10000, longWords)];
C.autoSplitCues(sc2, null, [500, 9500]);
check('silent: out-of-window points ignored (fallback)', sc2.length === 2 && sc2[0].t1 > 1000 && sc2[0].t1 < 9000 && sc2[0].t1 !== 500 && sc2[0].t1 !== 9500, String(sc2[0].t1));
// 3. span too short for a guarded cut -> proportional
const sc3 = [mkCue(0, 1500, longWords)];
C.autoSplitCues(sc3, null, [700]);
check('silent: short span ignores points', sc3.length === 2 && sc3[0].t1 !== 700, String(sc3[0] && sc3[0].t1));
// 4. untimed text cue still splits, stays untimed
const sc4 = [mkCue(null, null, longWords)];
eq('silent: txt cue splits', C.autoSplitCues(sc4, null, [6600]), 1);
check('silent: txt cue remains untimed', sc4[0].t0 === null && sc4[1].t1 === null);
// 5. helper sanity: too-short line has no break
eq('silent: short line no break', C.chooseSilentBreak('short line', 0, 10000, [5000]), null);

/* ---------- serialize: splice mode ---------- */
const m3 = C.parse(SRT, 'srt');
m3.cues[1].text = 'edited text here';
const spliced = C.serializeModel(m3);
check('splice: timing lines verbatim', spliced.includes('00:00:01,000 --> 00:00:03,000\r\n'));
check('splice: CRLF preserved', spliced.includes('\r\n'));
check('splice: edit present', spliced.includes('edited text here'));
check('splice: cue count preserved', (spliced.match(/-->/g) || []).length === 7);

/* ---------- serialize: regen mode ---------- */
m2.structureDirty = true;
const regen = C.serializeModel(m2);
const regenLines = regen.split('\n').map(l => l.replace(/\r$/, ''));
const numbers = regenLines.filter(l => /^\d+$/.test(l));
eq('regen: sequential numbering', numbers.join(','), '1,2,3,4,5,6,7,8');
check('regen: all timing lines well-formed', regenLines.filter(l => l.includes('-->')).every(l => /^\d{2}:\d{2}:\d{2},\d{3} --> \d{2}:\d{2}:\d{2},\d{3}$/.test(l)));
check('regen: ends with newline', regen.endsWith('\n') || regen.endsWith('\r\n'));
const vtt = C.parse('WEBVTT\n\n00:01.000 --> 00:03.000\nHello world\n\n00:03.500 --> 00:05.000\nSecond cue\n', 'vtt');
vtt.structureDirty = true;
const vttOut = C.serializeModel(vtt);
check('regen VTT: WEBVTT header', vttOut.startsWith('WEBVTT'));
check('regen VTT: dot timings', vttOut.includes('00:00:01.000 --> 00:00:03.000'));

/* ---------- AI prompt + parse ---------- */
const m4 = C.parse(SRT, 'srt');
const prompt = C.buildAiPrompt('Fix recognition mistakes only.', null, m4.cues, [2, 3]);
check('ai prompt: instruction first', prompt.startsWith('Fix recognition mistakes only.'));
check('ai prompt: context marked read-only', prompt.includes('Context only (read-only'));
check('ai prompt: numbered targets', prompt.includes('1. ') && prompt.includes('2. '));
check('ai prompt: reply contract', prompt.includes('Reply with ONLY'));
const okParse = C.parseNumberedResult('Here is the result:\n1. Cat روی Linux\n2) خط دوم\n3. Third line', 3);
eq('ai parse: numbered reply accepted', JSON.stringify(okParse.lines), JSON.stringify(['Cat روی Linux', 'خط دوم', 'Third line']));
const badParse = C.parseNumberedResult('1. only one', 3);
check('ai parse: count mismatch rejected', !!badParse.error, JSON.stringify(badParse));
const emptyParse = C.parseNumberedResult('1. \n2. x\n3. y', 3);
check('ai parse: empty line rejected', !!emptyParse.error, JSON.stringify(emptyParse));
const termPrompt = C.buildTermFinderPrompt(m4.cues, [2]);
check('term prompt: format instruction', termPrompt.includes('transcribed form = correct form'));
eq('terms parse', JSON.stringify(C.textLinesToTerms('1. کت = Cat\nلینوکس = Linux\njunk line')), JSON.stringify([{ from: 'کت', to: 'Cat' }, { from: 'لینوکس', to: 'Linux' }]));
eq('google translate parse', C.parseGoogleTranslate([[['translated text', 'orig', null, null, 3]], null, 'en']), 'translated text');

/* ---------- audit regression cases (Patch 164: F01-F07, F15-F17, F24, F27) ---------- */
const escapeRegExp = new Function(script.match(/function escapeRegExp\(text\)\{[^\n]*/)[0] + '; return escapeRegExp')();
const escSample = 'Hello world. Price (USD) a.b';
check('F01: dot is literal', (escSample.match(new RegExp(escapeRegExp('.'), 'g')) || []).join('') === '..');
check('F01: paren query does not throw', (() => { try { return new RegExp(escapeRegExp('(USD)')).test(escSample); } catch (e) { return false; } })());
check('F02: digits/Roman/URL untouched', C.cleanRepeatsInText('Chapter III in ۱۳۹۹۹ and ۱۰۰۰ at www.google.com plus sooo').text === 'Chapter III in ۱۳۹۹۹ and ۱۰۰۰ at www.google.com plus sooo');
check('F02: Persian letter run still squeezed', C.cleanRepeatsInText('وااااا').text === 'وا');
const mF3 = C.parse('1\n00:00:01,000 --> 00:00:09,000\nShort first line stays here\nThis second line is quite long and will need splitting for sure, yes indeed, absolutely it will\n', 'srt');
C.autoSplitCues(mF3.cues, null);
check('F03: split does not duplicate untouched line', mF3.cues.length === 2 && mF3.cues[0].text.includes('Short first line') && !mF3.cues[1].text.includes('Short first line'));
check('F04: one-digit hour parses', C.parse('1\n0:00:01,000 --> 0:00:03,000\nodd\n', 'srt').cues.length === 1);
const mF5 = C.parse('1\n00:00:01,000 --> 00:00:05,000\nfirst paragraph\n\nsecond paragraph\n', 'srt');
check('F05: blank-line paragraph kept in cue', mF5.cues.length === 1 && mF5.cues[0].text === 'first paragraph\n\nsecond paragraph');
mF5.structureDirty = true;
check('F05+M8: blank line inside a cue is not written back; both paragraphs survive as consecutive lines', C.parse(C.serializeModel(mF5), 'srt').cues[0].text === 'first paragraph\nsecond paragraph' && !C.serializeModel(mF5).includes('first paragraph\n\nsecond paragraph'));
const mF6 = C.parse('WEBVTT - My title\nLanguage: fa\n\nSTYLE\n::cue { color: lime }\n\nNOTE\nA comment\n\ncust-1\n00:00:01.000 --> 00:00:03.000 align:start position:10%\nHello\n\n2\n00:00:04.000 --> 00:00:06.000\nWorld\n', 'vtt');
mF6.structureDirty = true;
const outF6 = C.serializeModel(mF6);
check('F06: VTT header/meta/STYLE/NOTE/id/settings preserved', outF6.startsWith('WEBVTT - My title\nLanguage: fa') && outF6.includes('STYLE\n::cue { color: lime }') && outF6.includes('NOTE\nA comment') && outF6.includes('cust-1\n00:00:01.000 --> 00:00:03.000 align:start position:10%'));
const mF7 = C.parse('[00:00:00.000 --> 00:00:05.000] This second line is quite long and will need splitting for sure yes indeed ok fine then\n', 'txt');
C.autoSplitCues(mF7.cues, null); mF7.structureDirty = true;
const outF7 = C.serializeModel(mF7);
check('F07: txt prefixes regenerated per split cue', outF7.includes('[00:00:00.000 --> ') && outF7.includes('] need splitting for sure') && !outF7.includes('[00:00:00.000 --> 00:00:05.000] splitting'));
check('F15: می boundary needs a word boundary', C.normalizePersianText('شیمی خوب است و رومی است') === 'شیمی خوب است و رومی است');
check('F15: recognized clitics keep half-space', C.normalizePersianText('APIها و PDFها').includes('API\u200cها') && C.normalizePersianText('APIها و PDFها').includes('PDF\u200cها'));
check('F16: dot-terms not glued', C.cleanPunctuationText('use the .env file and .NET core , ok') === 'use the .env file and .NET core, ok');
check('F17: decimal is not a break point', (() => { const s2 = 'We released version 1.29 last week and improved the synchronisation of the subtitles greatly'; const b = C.findBreakInLine(s2); return s2.slice(0, b).trimEnd().endsWith('1.29 last week and'); })());
check('F24: AI chatter after blank line dropped', C.parseNumberedResult('1. Salut\n\nHope this helps!', 1).lines.join('') === 'Salut');
check('F27: glossary neither chains nor crosses digit boundary', (() => { const g2 = C.parseGlossary('cat = dog\ndog = wolf\nGPT = GPT-5'); const r = C.applyGlossaryToText('The cat and GPT4 sat', g2.rules); return r.text === 'The dog and GPT4 sat' && r.count === 1; })());


/* ---------- audit round 2 (Patch 165: F08 close guard, F09 reset, F10 AI paste, F18 undo) ---------- */
function loadViaBridge(fmt, body) { for (const h of webviewHandlers) h({ data: 'LOAD\n' + fmt + '\n' + body }); }
loadViaBridge('srt', '1\n00:00:01,000 --> 00:00:03,000\nHello brave world\n\n2\n00:00:04,000 --> 00:00:06,000\nSecond cue here\n\n3\n00:00:07,000 --> 00:00:09,000\nThird cue here\n');
check('F08: freshly loaded editor is clean', C.editorIsDirty() === false);
C.getModel().cues[0].text = 'Hello brave world edited';
check('F08: an edit makes the editor dirty', C.editorIsDirty() === true);
C.getModel().cues[0].text = C.getModel().cues[0].original;
check('F08: reverting the edit cleans the editor', C.editorIsDirty() === false);

C.getModel().cues[0].text = 'changed text';
sandbox.__confirm = false;
C.reset();
check('F09: declined reset leaves edits intact', C.getModel().cues[0].text === 'changed text');
sandbox.__confirm = true;
C.reset();
check('F09: confirmed reset restores the loaded text', C.getModel().cues[0].text === 'Hello brave world');
C.doUndo();
check('F09: reset is undoable', C.getModel().cues[0].text === 'changed text');
C.doRedo();
check('F09: redo reapplies the reset', C.getModel().cues[0].text === 'Hello brave world');
sandbox.__confirm = false;

byId.get('ai-preset').value = 'clean';
await C.copyAiPrompt('polish');
C.getModel().cues.splice(0, 0, { id: 999001, start: 0, end: 0, label: '', original: '', text: 'INSERTED', t0: 0, t1: 1000, prefix: '' });
byId.get('ai-result').value = '1. Uno\n2. Dos\n3. Tres';
byId.get('preview').children.length = 0;
C.applyPastedResult();
check('F10: reply still resolves to the same cues after an insert (preview opened)', byId.get('preview').children.length > 0 && C.getModel().cues[1].text === 'Hello brave world' && C.getModel().cues[0].text === 'INSERTED');
C.getModel().cues.splice(0, 1);
previewBoxReset();
function previewBoxReset() { byId.get('preview').replaceChildren(); }
await C.copyAiPrompt('polish');
C.getModel().cues[0].text = 'typed over meanwhile';
byId.get('ai-result').value = '1. Uno\n2. Dos\n3. Tres';
const f10snap = C.getModel().cues.map(c => c.text).join('|');
C.applyPastedResult();
check('F10: reply rejected when a target cue changed meanwhile', C.getModel().cues.map(c => c.text).join('|') === f10snap && byId.get('preview').children.length === 0);

check('F18: repeated undo stays safe', (() => { try { C.doUndo(); C.doUndo(); return Array.isArray(C.getModel().cues); } catch (e) { return false; } })());
check('F22: light-mode root text colour present', html.includes(':root,body{color:#16202e}'));
check('F23: translate button labelled online', html.includes('Translate now (online)'));
check('F23: translate consent text present', html.includes('sends the selected transcript text to Google Translate'));
check('F31: glossary flush wiring present', html.includes('pagehide') && html.includes('flushGlossarySave'));
check('F08: QUERY_CLOSE handshake present', html.includes('QUERY_CLOSE') && html.includes('CLOSE_OK'));
check('F18: header undo/redo buttons present', html.includes('id="undo-top"') && html.includes('id="redo-top"'));


/* ---------- UI/UX round (labels, card timings, copy-update, cue audio) ---------- */
check('UX: plainer save labels', html.includes('>Save a copy</button>') && html.includes('>Overwrite original</button>') && !html.includes('>Save refined copy</button>'));
check('UX: reset lives in the toolbox, not the header', html.indexOf('id="reset"') > html.indexOf('id="tools"'));
const fastCues = [
  { t0: 0, t1: 1000, text: 'This is a very long sentence that reads far too quickly indeed' },
  { t0: 2000, t1: 9000, text: 'This second line is quite long and will need splitting for sure, yes indeed, absolutely it will' },
  { t0: 10000, t1: 13000, text: 'Short one.' },
];
const fastKinds = C.analyzeTimings(fastCues, 'srt').map(f => f.kind);
check('UX: analyzeTimings flags fast-reading cue', fastKinds.includes('fast'), fastKinds.join(','));
check('UX: analyzeTimings flags too-long cue', fastKinds.includes('long'), fastKinds.join(','));
check('UX: copy-update protocol present', html.includes('copy-update') && html.includes('lastCopyPath'));
check('UX: side-panel toolbox CSS present', html.includes('#tools[open]{position:fixed'));
check('UX: cue buttons faintly visible', html.includes('button[data-op]{opacity:.5'));
loadViaBridge('srt', '1\n00:00:01,000 --> 00:00:03,000\nHello brave world\n\n2\n00:00:04,000 --> 00:00:06,000\nSecond cue here\n');
{
  const frag = byId.get('content').children[0];
  const head = frag.children[0].children[0];
  const lab = head.children[2];
  check('UX: card shows timing range', lab.textContent.includes('00:00:01,000') && lab.textContent.includes('→'), lab.textContent);
  check('UX: card shows duration and cps', /2\.0s/.test(lab.textContent) && /cps/.test(lab.textContent), lab.textContent);
}
for (const h of webviewHandlers) h({ data: 'AUDIO\nmy recording (final).wav' });
check('UX: audio bar appears with virtual-host source', byId.get('audio-bar').hidden === false && byId.get('audio-bar').children.some(el => (el.src || '').startsWith('https://whispermedia.local/my%20recording')));

/* ---------- go-to-line from preview/findings lists ---------- */
{
  loadViaBridge('srt', '1\n00:00:01,000 --> 00:00:02,000\nAlpha cue text\n\n2\n00:00:03,000 --> 00:00:04,000\nBravo cue text\n\n3\n00:00:05,000 --> 00:00:06,000\nCharlie cue text\n');
  const textareas = [];
  const walkAll = (n) => { for (const ch of n.children || []) { if (ch.tagName === 'TEXTAREA') textareas.push(ch); walkAll(ch); } };
  walkAll(byId.get('content'));
  eq('goline: model parses 3 cues', C.getModel().cues.length, 3);
  eq('goline: 3 cue fields rendered', textareas.length, 3);
  const resetFlags = () => textareas.forEach(t => { t._focused = false; t._scrolled = false; t.classList.remove('flash'); });
  C.jumpToCue(1);
  check('goline: jumpToCue focuses, scrolls and flashes the cue', textareas[1]._focused && textareas[1]._scrolled && textareas[1].classList.contains('flash'));
  resetFlags();
  C.showPreview('Test preview', [
    { index: 0, label: 'change on cue 1' },
    { from: 'Charlie cue text', label: 'change resolved by from-text' },
  ], null);
  const rows = byId.get('preview').children.filter(el => (el.className || '').includes('prow'));
  eq('goline: preview rows rendered', rows.length, 2);
  const lab2 = rows[1].children[1];
  check('goline: go-to-line row is labelled and focusable', lab2.title === 'Go to this line' && lab2.tabIndex === 0);
  rows[1]._fire('click', { target: lab2 });
  check('goline: row click (from-text) jumps to cue 3 with flash', textareas[2]._focused && textareas[2]._scrolled && textareas[2].classList.contains('flash') && !textareas[0]._focused);
  resetFlags();
  rows[0]._fire('click', { target: rows[0].children[0] });
  check('goline: checkbox click does not jump', !textareas[0]._focused && !textareas[0]._scrolled);
  const lab1 = rows[0].children[1];
  lab1._fire('keydown', { key: 'Enter', preventDefault() {} });
  check('goline: Enter on row label jumps to cue 1', textareas[0]._focused && textareas[0].classList.contains('flash'));
  C.clearPreview();
}


/* ---------- audit round 2 (H1-H6, M3-M8, L1-L3, UI) ---------- */
// M7: mixed timestamp forms on the two sides of one timing line
eq('audit2 M7: mixed short/long timing start', C.parseTimingMs('59:59.500 --> 01:00:01.000').t0, 3599500);
eq('audit2 M7: mixed short/long timing end', C.parseTimingMs('59:59.500 --> 01:00:01.000').t1, 3601000);
eq('audit2 M7: mixed forms in a full SRT cue', C.parse('1\n59:59.500 --> 01:00:01.000\nMixed forms\n', 'srt').cues[0].t1, 3601000);
// M6: regenerated SRT keeps cue settings/coordinate tokens
{
  const mM6 = C.parse('1\n00:00:01,000 --> 00:00:03,000 X1:10 X2:20\nHello\n', 'srt');
  mM6.structureDirty = true;
  check('audit2 M6: SRT settings preserved on regeneration', C.serializeModel(mM6).includes('00:00:01,000 --> 00:00:03,000 X1:10 X2:20'), C.serializeModel(mM6));
}
// M8 splice path: untouched blank-paragraph cue also loses the blank line on save
{
  const mM8 = C.parse('1\n00:00:01,000 --> 00:00:03,000\nfirst para\n\nsecond para\n', 'srt');
  const outM8 = C.serializeModel(mM8);
  check('audit2 M8: splice save writes no blank line inside the cue', !outM8.includes('first para\n\nsecond para') && outM8.includes('first para\nsecond para'), JSON.stringify(outM8));
}
// M4: strict numbered-reply parsing
{
  const dec = C.parseNumberedResult('1. first part\n1.5 percent more\n2. second', 2);
  eq('audit2 M4: decimal in wrapped continuation stays text', JSON.stringify(dec.lines), JSON.stringify(['first part 1.5 percent more', 'second']));
  const decFirst = C.parseNumberedResult('1.5 percent\n2. تموم', 2);
  check('audit2 M4: leading decimal is not item 1', !!decFirst.error, JSON.stringify(decFirst));
  const fenced = C.parseNumberedResult('```\n1. Alpha\n2. Beta\n```', 2);
  eq('audit2 M4: markdown fences stripped', JSON.stringify(fenced.lines), JSON.stringify(['Alpha', 'Beta']));
  const chatty = C.parseNumberedResult('1. Alpha\n2. Beta\nHope this helps!', 2);
  check('audit2 M4: trailing chatter flagged, lines intact', chatty.trailing === true && JSON.stringify(chatty.lines) === JSON.stringify(['Alpha', 'Beta']), JSON.stringify(chatty));
  const disordered = C.parseNumberedResult('1. Alpha\n3. Gamma\n2. Beta', 3);
  check('audit2 M4: out-of-order numbering rejected', !!disordered.error, JSON.stringify(disordered));
  const dashed = C.parseNumberedResult('1 - Alpha\n2) Beta', 2);
  eq('audit2 M4: dash delimiter accepted', JSON.stringify(dashed.lines), JSON.stringify(['Alpha', 'Beta']));
}
// L1c: Arabic-only text keeps ة; Persian-context text converts it
check('audit2 L1: Arabic-only teh marbuta untouched', C.normalizePersianText('\u0645\u062f\u0631\u0633\u0629') === '\u0645\u062f\u0631\u0633\u0629');
check('audit2 L1: Persian-context teh marbuta converts', C.normalizePersianText('\u06a9\u062a\u0627\u0628 \u0645\u062f\u0631\u0633\u0629').includes('\u0645\u062f\u0631\u0633\u0647'));
// L2: emoticons keep their preceding space; ordinary spacing still cleaned
eq('audit2 L2: emoticon space preserved', C.cleanPunctuationText('say hello :) and ;( ok'), 'say hello :) and ;( ok');
eq('audit2 L2: ordinary space-before-punct still removed', C.cleanPunctuationText('hello , world'), 'hello, world');
// H6 + UI strings
check('audit2 H6: drawer widened to 560px with wide-viewport content margin', html.includes('width:min(560px,94vw)') && html.includes('@media(min-width:721px){body:has(#tools[open]) #content{margin-right:min(560px,94vw)}}'));
check('audit2 UI: footer wording matches button labels', html.includes('“Save a copy” writes a sibling .refined file; “Overwrite original” overwrites the source.'));
check('audit2 UI: timing-warning legend present', html.includes('Orange time label = timing/readability warning'));
check('audit2 M5: terminology changes carry from/detail', html.includes('from:c.text,detail:text,apply:'));
check('audit2 L3: QUERY_CLOSE flushes glossary first', html.includes('QUERY_CLOSE"){flushGlossarySave();'));
check('audit2 M3: single running flag guards translation', html.includes('gtRunning') && html.includes('gtRunning=false'));
// UI: wrapped-row estimate + unsaved marker
check('audit2 UI: estimateRows grows for wrapped lines', C.estimateRows('x'.repeat(200)) >= 3);
eq('audit2 UI: estimateRows floor is 2', C.estimateRows('ab'), 2);
{
  loadViaBridge('srt', '1\n00:00:01,000 --> 00:00:03,000\nAlpha\n\n2\n00:00:04,000 --> 00:00:06,000\nBeta\n');
  C.updateStatus();
  check('audit2 UI: freshly loaded editor shows no unsaved marker', !byId.get('status').textContent.includes('unsaved changes'), byId.get('status').textContent);
  C.getModel().cues[0].text = 'Alpha edited';
  C.updateStatus();
  check('audit2 UI: edited editor shows the unsaved marker', byId.get('status').textContent.includes('unsaved changes'), byId.get('status').textContent);
}
// H2: Ctrl+Z stays native outside cue fields; app undo inside cue fields
{
  loadViaBridge('srt', '1\n00:00:01,000 --> 00:00:03,000\nFirst cue\n\n2\n00:00:04,000 --> 00:00:06,000\nSecond cue\n');
  C.getModel().cues[0].text = 'typed edit';
  sandbox.__confirm = true;
  C.reset();
  sandbox.__confirm = false;
  check('audit2 H2 setup: reset restored the original text', C.getModel().cues[0].text === 'First cue');
  const fireKey = (target) => { const ev = { key: 'z', ctrlKey: true, metaKey: false, shiftKey: false, isComposing: false, target, preventDefault() { this._pd = true; } }; for (const h of sandbox.document._handlers.keydown || []) h(ev); return ev; };
  const nonCueField = { dataset: {}, closest: () => ({}) };
  const evNative = fireKey(nonCueField);
  check('audit2 H2: Ctrl+Z in a non-cue field is left to the field (native undo)', C.getModel().cues[0].text === 'First cue' && !evNative._pd);
  const cueField = { dataset: { idx: '0' }, closest: () => ({}) };
  const evApp = fireKey(cueField);
  check('audit2 H2: Ctrl+Z in a cue field performs the editor undo', C.getModel().cues[0].text === 'typed edit' && !!evApp._pd);
}
// H1: translateNow matches results back by segment id, not by position
{
  loadViaBridge('srt', '1\n00:00:01,000 --> 00:00:02,000\nAlpha\n\n2\n00:00:03,000 --> 00:00:04,000\nBeta\n\n3\n00:00:05,000 --> 00:00:06,000\nGamma\n');
  byId.get('ai-preset').value = 'pro';
  byId.get('ai-target').value = 'en';
  sandbox.__confirm = true;
  let mutated = false;
  sandbox.fetch = async () => {
    if (!mutated) {
      mutated = true;
      const m = C.getModel();
      m.cues.splice(0, 0, { id: 999002, start: 0, end: 0, label: '', original: '', text: 'INSERTED', t0: 0, t1: 1000, prefix: '' });
      const beta = m.cues.find(c => c.text === 'Beta');
      if (beta) beta.text = 'Beta user edit';
    }
    return { ok: true, json: async () => [[['TRANSLATED', null, null, null, 1]]] };
  };
  await C.translateNow();
  sandbox.__confirm = false;
  const rows = byId.get('preview').children.filter(el => (el.className || '').includes('prow'));
  eq('audit2 H1: translation preview still offers every fetched segment', rows.length, 3);
  const clickApply = (root) => {
    const stack = [root];
    while (stack.length) {
      const n = stack.pop();
      if (n.textContent === 'Apply checked') { n._fire('click', {}); return true; }
      for (const ch of n.children || []) stack.push(ch);
    }
    return false;
  };
  check('audit2 H1: preview Apply button found', clickApply(byId.get('preview')));
  const byText = (t) => C.getModel().cues.filter(c => c.text === t).length;
  check('audit2 H1: untouched segments translated by id despite the insert', byText('TRANSLATED') === 2, C.getModel().cues.map(c => c.text).join('|'));
  check('audit2 H1: segment edited during fetch keeps the user text (not overwritten)', byText('Beta user edit') === 1 && byText('Beta') === 0);
  check('audit2 H1: segment inserted during fetch is untouched', byText('INSERTED') === 1);
}

// UI-03: saves must not inject bidi control marks into RTL lines
{
  const fa = '\u0633\u0644\u0627\u0645 \u062f\u0646\u06cc\u0627 hello';
  const out = C.serializeModel(C.parse('1\n00:00:01,000 --> 00:00:03,000\n' + fa + '\n', 'srt'));
  check('UI-03: serialized RTL line has no bidi control marks', !/\u200f|\u202b|\u202c/.test(out), JSON.stringify(out));
}
// UI-02: undo/redo restore resets typing coalescing
check('UI-02: restore resets typing coalescing', html.includes('function restore(snap){lastTypeSnapAt=0;lastTypeField=-1;'));
// UI-06: Ctrl+S explains when saving is unavailable
check('UI-06: Ctrl+S announces when save is disabled', html.includes('Saving a copy is not available for this transcript'));
// UI-01: auto-split preview must not overwrite edits made while it is open
{
  const longText = 'word '.repeat(30).trim();
  loadViaBridge('srt', '1\n00:00:01,000 --> 00:00:09,000\n' + longText + '\n\n2\n00:00:10,000 --> 00:00:12,000\nSecond\n');
  byId.get('auto-split')._fire('click', {});
  const clickApply2 = (root) => { const stack = [root]; while (stack.length) { const n = stack.pop(); if (n.textContent === 'Apply checked') { n._fire('click', {}); return true; } for (const ch of n.children || []) stack.push(ch); } return false; };
  check('UI-01: auto-split preview offered', byId.get('preview').children.some(el => (el.className || '').includes('prow')));
  C.getModel().cues[0].text = 'USER EDIT AFTER PREVIEW';
  check('UI-01: Apply button found', clickApply2(byId.get('preview')));
  check('UI-01: edit typed after preview survived Apply', C.getModel().cues.length === 2 && C.getModel().cues[0].text === 'USER EDIT AFTER PREVIEW', C.getModel().cues.map(c => c.text).join('|'));
}
console.log('\n' + pass + ' passed, ' + fail + ' failed');
process.exit(fail ? 1 : 0);
