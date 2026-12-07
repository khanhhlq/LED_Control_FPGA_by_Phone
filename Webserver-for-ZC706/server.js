
const express = require('express');
const path = require('path');
const { execFile } = require('child_process');

const app = express();
const PORT = 3001;
const MAIN = '/home/nahlab01/Khanh/main';

let ledValue = null;
let busy = false;

// Middleware
app.use(express.json());
app.use(express.static(path.join(__dirname, 'public')));

// Get the last commanded LED value
app.get('/state', (req, res) => {
    res.json({
        success: true,
        value: ledValue
    });
});

// Receive LED control command
app.post('/send', (req, res) => {
    const { bits, value } = req.body || {};

    const n = typeof bits === 'string' &&
        /^[01]{4}$/.test(bits)
        ? parseInt(bits, 2)
        : value;

    // Validate 4-bit LED value
    if (!Number.isInteger(n) || n < 0 || n > 15) {
        return res.status(400).json({
            success: false,
            error: 'Invalid LED value'
        });
    }

    if (busy) {
        return res.status(409).json({
            success: false,
            error: 'FPGA busy'
        });
    }

    busy = true;

    // Execute C application
    execFile(MAIN, ['-n', String(n)],
        { timeout: 3000 },
        (error, stdout) => {
            busy = false;

            if (error) {
                ledValue = null;
                console.error(error.message);

                return res.status(500).json({
                    success: false,
                    error: 'FPGA command failed'
                });
            }

            ledValue = n;
            console.log(stdout.trim());

            res.json({
                success: true,
                value: n
            });
        }
    );
});

// Start Web Server
app.listen(PORT, '127.0.0.1', () => {
    console.log('ZC706 LED Control Server');
    console.log('http://127.0.0.1:' + PORT);
});
