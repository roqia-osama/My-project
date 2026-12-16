import express from 'express';
import http from 'node:http';
import net from 'node:net';
import path from 'node:path';
import fs from 'node:fs';
import { spawn, execSync, type ChildProcess } from 'node:child_process';
import dotenv from 'dotenv';

dotenv.config();

function resolveGatewayPort(): number {
  const portArgIdx = process.argv.indexOf('--port');
  if (portArgIdx !== -1 && process.argv[portArgIdx + 1]) {
    const cliPort = Number(process.argv[portArgIdx + 1]);
    if (Number.isInteger(cliPort) && cliPort > 0) return cliPort;
  }
  // When running behind container nginx on PORT=8080 (NGINX_PORT=8080), bind to DEFAULT_APP_PORT (3000)
  if (process.env.NGINX_PORT && process.env.PORT === process.env.NGINX_PORT) {
    return Number(process.env.DEFAULT_APP_PORT || 3000);
  }
  return Number(process.env.DEFAULT_APP_PORT || process.env.PORT || 3000);
}

const PORT = resolveGatewayPort();
const PREFERRED_CPP_PORT = Number(process.env.CPP_BACKEND_PORT || 8081);
const ROOT_DIR = process.cwd();
const CPP_BINARY = path.join(ROOT_DIR, 'build', 'ecc_server');

function ensureCppBackendCompiled(): void {
  if (!fs.existsSync(CPP_BINARY)) {
    console.log('[server] Compiling C++ backend (ecc_server)...');
    execSync('make all', { cwd: ROOT_DIR, stdio: 'inherit' });
  }
}

function tryBindPort(port: number): Promise<number | null> {
  return new Promise((resolve) => {
    const tester = net.createServer();
    tester.once('error', () => {
      resolve(null);
    });
    tester.once('listening', () => {
      const addr = tester.address();
      const bound = typeof addr === 'object' && addr ? addr.port : port;
      tester.close(() => resolve(bound));
    });
    tester.listen(port, '127.0.0.1');
  });
}

async function resolveCppPort(): Promise<number> {
  if (PREFERRED_CPP_PORT !== PORT) {
    const preferred = await tryBindPort(PREFERRED_CPP_PORT);
    if (preferred !== null) return preferred;
  }
  const alt = PORT !== 8081 ? await tryBindPort(8081) : null;
  if (alt !== null) return alt;
  const ephemeral = await tryBindPort(0);
  if (ephemeral !== null) return ephemeral;
  throw new Error('Unable to find a free local port for the C++ backend');
}

function startCppBackend(cppPort: number): ChildProcess {
  ensureCppBackendCompiled();
  const buildDir = path.join(ROOT_DIR, 'build');
  const existingLd = process.env.LD_LIBRARY_PATH ? `:${process.env.LD_LIBRARY_PATH}` : '';
  const child = spawn(CPP_BINARY, [], {
    cwd: ROOT_DIR,
    env: {
      ...process.env,
      CPP_BACKEND_PORT: String(cppPort),
      LD_LIBRARY_PATH: `${buildDir}${existingLd}`,
    },
    stdio: ['ignore', 'inherit', 'inherit'],
  });

  child.on('exit', (code, signal) => {
    console.error(`[server] C++ backend exited (code=${code}, signal=${signal})`);
  });

  return child;
}

async function waitForCppBackend(cppPort: number, timeoutMs = 10000): Promise<void> {
  const start = Date.now();
  while (Date.now() - start < timeoutMs) {
    try {
      const ok = await new Promise<boolean>((resolve) => {
        const req = http.get(`http://127.0.0.1:${cppPort}/api/health`, (res) => {
          res.resume();
          resolve(res.statusCode === 200);
        });
        req.on('error', () => resolve(false));
        req.setTimeout(500, () => {
          req.destroy();
          resolve(false);
        });
      });
      if (ok) return;
    } catch {
      // retry
    }
    await new Promise((r) => setTimeout(r, 150));
  }
  throw new Error(`C++ backend failed to respond on port ${cppPort} within ${timeoutMs}ms`);
}

function listenWithRetry(app: express.Express, port: number, host: string, cleanup: () => void, retries = 10): void {
  const httpServer = app.listen(port, host, () => {
    console.log(`[server] Web gateway listening on http://localhost:${port} (${host}:${port})`);
  });
  httpServer.on('error', (err: NodeJS.ErrnoException) => {
    if (err.code === 'EADDRINUSE' && retries > 0) {
      console.warn(`[server] Port ${port} busy during restart, retrying in 250ms...`);
      setTimeout(() => listenWithRetry(app, port, host, cleanup, retries - 1), 250);
      return;
    }
    console.error('[server] HTTP gateway error:', err);
    cleanup();
    process.exit(1);
  });
}

async function bootstrap(): Promise<void> {
  const cppPort = await resolveCppPort();
  const cppChild = startCppBackend(cppPort);
  const cleanup = () => {
    if (!cppChild.killed) {
      cppChild.kill('SIGTERM');
    }
  };
  process.on('exit', cleanup);
  process.on('SIGINT', () => { cleanup(); process.exit(0); });
  process.on('SIGTERM', () => { cleanup(); process.exit(0); });
  process.on('uncaughtException', (err) => {
    console.error('[server] Uncaught exception:', err);
    cleanup();
    process.exit(1);
  });
  process.on('unhandledRejection', (err) => {
    console.error('[server] Unhandled rejection:', err);
    cleanup();
    process.exit(1);
  });

  const app = express();
  app.set('trust proxy', true);

  // Never expose private/ or db/ or .env as public files
  app.use((req, res, next) => {
    if (req.path.startsWith('/private') || req.path.startsWith('/db') || req.path === '/.env' || req.path.startsWith('/.env')) {
      res.status(404).json({ ok: false, error: 'Not found' });
      return;
    }
    next();
  });

  // Transparently proxy ALL /api/* traffic to the C++ HTTP server (preserving cookies, Range, and downloads)
  app.use('/api', (req, res) => {
    const forwardHeaders: Record<string, string | string[] | undefined> = {
      ...req.headers,
      host: req.headers.host || `127.0.0.1:${PORT}`,
      'x-forwarded-for': req.ip || req.socket.remoteAddress || '127.0.0.1',
      'x-forwarded-proto': req.protocol || (req.secure ? 'https' : 'http'),
      'x-forwarded-host': req.get('host') || '',
    };

    const proxyReq = http.request(
      {
        hostname: '127.0.0.1',
        port: cppPort,
        path: req.originalUrl,
        method: req.method,
        headers: forwardHeaders,
      },
      (proxyRes) => {
        res.status(proxyRes.statusCode || 502);
        for (const [key, val] of Object.entries(proxyRes.headers)) {
          if (val !== undefined) {
            res.setHeader(key, val);
          }
        }
        proxyRes.pipe(res);
      }
    );

    proxyReq.on('error', (err) => {
      console.error('[proxy] C++ backend error:', err.message);
      if (!res.headersSent) {
        res.status(502).json({ ok: false, error: 'Calculation backend unavailable' });
      }
    });

    req.pipe(proxyReq);
  });

  const isProd = process.env.NODE_ENV === 'production' || (fs.existsSync(path.join(ROOT_DIR, 'dist', 'index.html')) && !process.env.VITE_DEV_FORCE);

  if (!isProd) {
    const { createServer: createViteServer } = await import('vite');
    const [, vite] = await Promise.all([
      waitForCppBackend(cppPort),
      createViteServer({
        server: { middlewareMode: true },
        appType: 'spa',
      }),
    ]);
    app.use(vite.middlewares);
  } else {
    await waitForCppBackend(cppPort);
    const distDir = path.join(ROOT_DIR, 'dist');
    app.use('/assets', express.static(path.join(ROOT_DIR, 'public', 'assets')));
    app.use(express.static(distDir));
    app.get('*', (_req, res) => {
      res.sendFile(path.join(distDir, 'index.html'));
    });
  }

  listenWithRetry(app, PORT, '0.0.0.0', cleanup);
}

bootstrap().catch((err) => {
  console.error('[server] Fatal startup error:', err);
  process.exit(1);
});
