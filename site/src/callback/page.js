// The page that Spotify sends the browser back to: it passes Spotify's answer on to the panel in the home network (callback.js).
import { target } from './callback.js';
import { t, th } from '../text.js';
// texts: cb.none cb.foreign cb.public cb.nocode

const r = target(location.search), say = document.getElementById('say');
if (r.problem) say.innerHTML = th(r.problem);
else {
  say.textContent = r.error ? t('cb.error', { error: r.error }) : t('cb.sending');
  const m = document.getElementById('manual'); m.innerHTML = th('cb.manual', { go: r.go }); m.hidden = false;
  location.replace(r.go);  // a navigation of the whole page from https to http is allowed; a fetch would be blocked as mixed content
}
