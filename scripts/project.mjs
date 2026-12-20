// The names of the project, in one place: every script takes them from here.
import { readFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

export const root = join(dirname(fileURLToPath(import.meta.url)), '..');
/** The name of the device, of the files of a release, and of the panel's own network. */
export const NAME = 'now-playing', TITLE = 'Now Playing', BOARD = 'cosmic-unicorn', FILE = `${NAME}-${BOARD}`;
/** Where releases are published (Forgejo). The repository is private for now, so a panel looks there only when somebody gives it this address. */
export const FORGEJO = 'https://git.spooo.ky', REPOSITORY = 'PhantomOffKanagawa/now-playing';
/** Forgejo's address for a file of the newest release: /{owner}/{repo}/releases/download/latest/{file}. */
export const LATEST = `${FORGEJO}/${REPOSITORY}/releases/download/latest/`;
export const version = () => JSON.parse(readFileSync(join(root, 'package.json'), 'utf8')).version;
