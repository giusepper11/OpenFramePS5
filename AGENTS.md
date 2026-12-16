# OpenFramePS5

- Use English for code, documentation and OpenSpec artifacts.
- Run the local CLI with `pnpm exec openspec` wherever a workflow says `openspec`.
- Keep the C99 library independent of development tools and game adapters.
- For public behavior changes, update the relevant OpenSpec scenarios and C tests together.
- Prefer `docker compose run --rm --build dev` from the repository root for development checks. Edit files on the host and keep Docker inputs in sync with new source directories.
- For native builds, use `pnpm run check` for specs and host tests or `cmake -P cmake/check.cmake` for host tests alone.
- Identify synthetic inputs and distinguish host results from PS5 hardware measurements.
