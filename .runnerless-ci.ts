import { BadgeSize, BadgeSource, badge, workflow } from "runnerless/v1";

// Enforce conventional-commit PR titles (`ci-toolkit/pull-request-title`) and
// publish the CI timing badge alongside the Runnerless Codex review gate
// (`codex/review-gate`).
const program = workflow()
  .titlePolicy()
  .use(badge("badge", BadgeSize.Medium, BadgeSource.SlowestJob));

export function configure(): void { program.configure(); }
export function run(): void { program.run(); }
