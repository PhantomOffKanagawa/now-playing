// The same Improv Serial SDK as Tidepool. The launch button normally owns
// the connection. If the log is open, lend its port to the SDK dialog instead.
import '@improv-wifi/serial-sdk';
import '@improv-wifi/serial-sdk/dist/serial-provision-dialog.js';

export function wifiSetup(button, link, report, refresh) {
  button.addEventListener('closed', event => report(event.detail));
  button.addEventListener('click', async event => {
    if (!event.target.closest('[slot=activate]')) return;
    report({});
    if (!link.open) return;
    event.stopPropagation();
    event.preventDefault();
    if (link.borrowed) return;
    try {
      const result = await link.withPort(port => new Promise(resolve => {
        const dialog = document.createElement('improv-wifi-serial-provision-dialog');
        dialog.port = port;
        dialog.addEventListener('closed', e => resolve(e.detail), { once:true });
        document.body.append(dialog);
      }));
      report(result);
      if (link.open) refresh();
    } catch {
      report({error:true});
    }
  }, true);
}
