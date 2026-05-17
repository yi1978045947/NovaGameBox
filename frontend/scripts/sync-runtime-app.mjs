import { cpSync, existsSync, mkdirSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const frontendRoot = dirname(dirname(fileURLToPath(import.meta.url)));
const repoRoot = dirname(frontendRoot);
const source = join(frontendRoot, "app");
const outputs = ["Debug", "Release"].map((configuration) =>
  join(repoRoot, "bin", configuration, "frontend", "app")
);

if (!existsSync(source)) {
  throw new Error(`Missing frontend app source: ${source}`);
}

for (const target of outputs) {
  mkdirSync(target, { recursive: true });
  cpSync(source, target, { recursive: true, force: true });
  console.log(`synced ${resolve(target)}`);
}
