import path from 'node:path';
import { fileURLToPath } from 'node:url';

const project = path.dirname(path.dirname(fileURLToPath(import.meta.url)));
export const publicDir = path.join(project, 'public');
export const libraryDir = process.env.ONELIB_LIBRARY ?? path.join(project, 'library');
export const port = Number(process.env.PORT ?? 4747);
