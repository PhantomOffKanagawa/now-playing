// The page that Spotify sends the browser back to (the redirect URI): it checks the state, trades the code for the refresh token
// (spotify.js) and goes back to the install page's Spotify step with the sign-in in the tab's session storage. The token is shown
// nowhere, logged nowhere and kept nowhere else. On any problem the page says why, with a way back.
import { KEYS, exchange, outcome, signInText } from '../spotify.js';
import { t, th } from '../text.js';
// texts: cb.none cb.denied cb.state cb.nocode

const say = document.getElementById('say'), back = document.getElementById('back'), redirect = document.documentElement.dataset.callback;
const kept = { state: sessionStorage.getItem(KEYS.state), verifier: sessionStorage.getItem(KEYS.verifier), client: sessionStorage.getItem(KEYS.client) };
const r = outcome(location.search, kept);
history.replaceState(null, '', location.pathname);  // the code is used once: a reload must not try it again
if (r.problem) { say.innerHTML = th(r.problem, { error: r.error || '' }); back.hidden = false; }
else {
  say.textContent = t('cb.working');
  exchange({ code: r.code, redirect, client: r.client, verifier: r.verifier }).then(token => {
    sessionStorage.setItem(KEYS.signin, signInText(r.client, token));
    sessionStorage.removeItem(KEYS.verifier); sessionStorage.removeItem(KEYS.state);
    location.replace('../install/#spotify');
  }).catch(e => { say.textContent = t('cb.exchange', { error: e.message }); back.hidden = false; });
}
