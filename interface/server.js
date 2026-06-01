const http = require('http');
const fs = require('fs');
const path = require('path');

const PORT = 8000;

const server = http.createServer((req, res) => {
    const parsedUrl = new URL(req.url, `http://${req.headers.host}`);
    let pathname = parsedUrl.pathname;

    if (pathname === '/api/log' && req.method === 'POST') {
        let body = '';

        req.on('data', chunk => {
            body += chunk.toString();
        });

        req.on('end', () => {
            try {
                const data = JSON.parse(body);
                console.log(`[BROWSER LOG] [${data.type.toUpperCase()}]`, data.message);
            } catch (e) {
                console.log(`[BROWSER LOG] Raw:`, body);
            }

            res.writeHead(200, { 'Content-Type': 'application/json' });
            res.end(JSON.stringify({ status: 'ok' }));
        });
        return;
    }

    if (pathname === '/') {
        pathname = '/auth';
    }

    if (!path.extname(pathname) && (pathname === '/auth' || pathname === '/hud' || pathname === '/inventory')) {
        pathname += '.html';
    }

    let filePath = path.join(__dirname, pathname);
    let extname = path.extname(filePath);
    let contentType = 'text/html';

    switch (extname) {
        case '.js': contentType = 'text/javascript'; break;
        case '.css': contentType = 'text/css'; break;
        case '.json': contentType = 'application/json'; break;
        case '.png': contentType = 'image/png'; break;
        case '.jpg': contentType = 'image/jpg'; break;
    }

    fs.readFile(filePath, (error, content) => {
        if (error) {
            if (error.code === 'ENOENT') {
                res.writeHead(404, { 'Content-Type': 'text/html' });
                res.end('<h1>404 File Tidak Ditemukan</h1>', 'utf-8');
                console.log(`[SERVER] File tidak ditemukan: ${filePath}`);
            } else {
                res.writeHead(500);
                res.end(`Server Error: ${error.code}`);
                console.log(`[SERVER] Error membaca file: ${error.code} - ${filePath}`);
            }
        } else {
            res.writeHead(200, { 'Content-Type': contentType });
            res.end(content, 'utf-8');
        }
    });
});

server.listen(PORT, '127.0.0.1', () => {
    console.log(`[CEF Server] Berjalan aktif di http://127.0.0.1:${PORT}`);
});