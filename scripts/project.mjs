// The names of the project, in one place: every script takes them from here.
import { readFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

export const root = join(dirname(fileURLToPath(import.meta.url)), '..');
/** The name of the device, of the files of a release, and of the panel's own network. */
export const NAME = 'now-playing', TITLE = 'Now Playing', BOARD = 'cosmic-unicorn', FILE = `${NAME}-${BOARD}`;
/** Where releases are published: on Forgejo while the repository is private (a panel looks there only when somebody gives it the
 *  address), and on GitHub once it is public there (its workflow gives every build GitHub's address, docs/UPDATES.md). */
export const MATRIX_FILE = NAME + '-matrix-portal-s3';
export const FORGEJO = 'https://git.spooo.ky', GITHUB = 'https://github.com', REPOSITORY = 'PhantomOffKanagawa/now-playing';
/** Forgejo's address for a file of the newest release: /{owner}/{repo}/releases/download/latest/{file}. */
export const LATEST = `${FORGEJO}/${REPOSITORY}/releases/download/latest/`;
/** GitHub's: /{owner}/{repo}/releases/latest/download/{file} (it answers with a redirect to where the file is; the panel follows it). */
export const GITHUB_LATEST = `${GITHUB}/${REPOSITORY}/releases/latest/download/`;
export const version = () => JSON.parse(readFileSync(join(root, 'package.json'), 'utf8')).version;
