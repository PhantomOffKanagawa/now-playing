# Releases and updates

## Where releases are

Releases are made by a workflow when the version in `package.json` rises on `main`, and by nothing else: on GitHub by
`.github/workflows/release.yml` (https://github.com/PhantomOffKanagawa/now-playing/releases), on Forgejo by `.forgejo/workflows/release.yml`
(https://git.spooo.ky/PhantomOffKanagawa/now-playing/releases). Each release has four firmware files. Starting with 0.4.0, GitHub releases also include the optional [Clock Studio card](../dashboard/README.md), `now-playing-clock.js`. Install or update the card separately from the panel.

| File | For |
|---|---|
| `now-playing-cosmic-unicorn.uf2` | The first install over USB (hold BOOTSEL while plugging in, copy the file onto the drive). |
| `now-playing-cosmic-unicorn.bin.gz` | An update over Wi-Fi; signed when the repository has a signing key. |
| `now-playing-cosmic-unicorn.bin.gz.md5` | Its checksum. |
| `now-playing-cosmic-unicorn.json` | The manifest that a panel reads at its Update address: the version, and where the update is. |

**On GitHub, where the repository is public, updates work by themselves.** The GitHub workflow builds every release with GitHub's address of
the newest release as the panels' Update address, so a panel installed from a GitHub release looks there every six hours and Home
Assistant shows the entity "Update" with an Install button when a newer version is out:

```
https://github.com/PhantomOffKanagawa/now-playing/releases/latest/download/now-playing-cosmic-unicorn.json
```

GitHub answers that address with a redirect to where the file is; the panel follows up to five redirects, over HTTPS without checking the
certificate (the chip cannot; what protects an update is its signature, below, and the checksum in the manifest). The manifest names the
update as a file beside it, so the update is fetched at the same address with `.bin.gz` in place of `.json`.

**On Forgejo the repository is private.** A panel cannot read a private repository without a token, and the firmware holds none. So a panel
built there looks for updates **nowhere** by default (the text "Update address" is empty), and releases are downloaded by hand:

- **First install:** download the `.uf2` (signed in to Forgejo) and copy it onto the panel as above.
- **Update over Wi-Fi:** download the `.bin.gz` and send it as it is:
  `.tools/esphome/venv/bin/python scripts/send.py <panel address> now-playing-cosmic-unicorn.bin.gz` (ESPHome's own `esphome upload` would
  compress it a second time). Or copy the `.uf2` over the cable again. A panel built with a key takes only a file signed with it (see below).

## Another address: Forgejo, or a copy on your own web server

Set the panel's **Update address** (a text entity, also on its web page) to the manifest; the panel looks at a new address within seconds, then
every six hours. Forgejo serves the newest release of a repository under the name `latest`:

```
https://git.spooo.ky/PhantomOffKanagawa/now-playing/releases/download/latest/now-playing-cosmic-unicorn.json
```

(Forgejo has `/releases/download/latest/<file>`; there is no `/releases/latest/download/` as on other forges.) Any other address that serves the
manifest with the `.bin.gz` beside it works too. A build can also start with an address: `npm run esphome -- --updates <address>`. The panel then
looks every six hours, and Home Assistant shows the entity "Update" with an Install button when the version there is not its own. It never installs by itself.

## Making a release

1. Raise the version in `package.json` (`npm version patch --no-git-tag-version`) and push to `main`.
2. The workflow sees a version without a release, builds the firmware (`npm run release`), runs the tests, makes the tag `v<version>` on that
   commit and the release with its files: with `gh` on GitHub, through the API with the job's token on Forgejo. A version that is released
   already does nothing; a version lower than the newest stops with an error.
3. Nothing else makes releases: there are no tags by hand.

On GitHub the workflow runs on `ubuntu-24.04`; on Forgejo it needs the runner with the label `docker` (it runs in `node:22-bookworm` and
installs Python, pigz, git, curl and g++). The first run fetches ESPHome and its compilers (about 1.4 GB) and keeps them in the Actions cache.

Optional secrets (Settings > Secrets and variables > Actions on GitHub; Settings > Actions > Secrets on Forgejo):

- `UPDATE_KEY`: the whole text of `private/update-key.pem`. Without it the release is built **unsigned**, and its notes say so in bold.
- `RELEASE_TOKEN` (Forgejo only): a token with write access to the repository, if the job's own token may not create releases.

`npm run release -- --check` checks files in `build/` the way the workflow does: the four files belong together, the manifest names the
version of `package.json` and the update's checksum, the program says its version, it fits the panel, and it holds nothing of
`private/leaks.txt` or this computer's user name.

## Signing

`npm run esphome -- --new-key` makes `private/update-key.pem` (RSA 3072, never in git). From then on every build holds its public half and
signs its update; such a panel installs from its Update address only what that key signed, and says why it refused anything else (the sensor
"Updates are"). Over the local network (`esphome upload`) it still takes an unsigned program, so that the owner can always repair it; a build
with `--gift` refuses that too. Keep a copy of the key outside this computer: without it, a panel that holds its public half can never be
updated over Wi-Fi again (USB always works).
