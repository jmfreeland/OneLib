import { libraryDir } from './config.js';
import { Library } from './library.js';

const [command, source] = process.argv.slice(2);
if (command !== 'import' || !source) {
  console.error('Usage: npm run import -- <folder or .m1p file>\nStop the app first if it is running.');
  process.exit(1);
}
const result = await (await Library.open(libraryDir)).importFrom(source);
console.log(`Found ${result.found}, added ${result.added}, already in library ${result.alreadyInLibrary}`);
for (const { file, error } of result.failed) console.error(`Skipped ${file}: ${error}`);
