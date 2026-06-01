const express = require('express');
const mysql = require('mysql2');
const app = express();
app.use(express.json());

const pool = mysql.createPool({
    host: 'localhost',
    user: 'root',
    password: 'password',
    database: 'iprp',
    waitForConnections: true,
    connectionLimit: 10,
}).promise();

// POST /save-character
app.post('/save-character', async (req, res) => {
    const {
        id, health, armour, posx, posy, posz, angel,
        interior, virtualworld, skin, level, money,
        kills, deaths, hungry, thirst, stamina, stress
    } = req.body;

    if (!id) return res.status(400).json({ success: false, message: 'Missing character id' });

    try {
        await pool.execute(
            `UPDATE characters SET 
        health=?, armour=?, posx=?, posy=?, posz=?, angel=?,
        interior=?, virtualworld=?, skin=?, level=?, money=?,
        kills=?, deaths=?, hungry=?, thirst=?, stamina=?, stress=?
       WHERE id=?`,
            [health, armour, posx, posy, posz, angel,
                interior, virtualworld, skin, level, money,
                kills, deaths, hungry, thirst, stamina, stress, id]
        );
        res.json({ success: true });
    } catch (err) {
        console.error(err);
        res.status(500).json({ success: false, message: err.message });
    }
});

app.listen(3000, () => console.log('API running on port 3000'));