require('dotenv').config();

const {
    Client,
    GatewayIntentBits,
    REST,
    Routes,
    SlashCommandBuilder,
    ActionRowBuilder,
    ButtonBuilder,
    ButtonStyle,
    ContainerBuilder,
    TextDisplayBuilder,
    SeparatorBuilder,
    SeparatorSpacingSize,
    MessageFlags,
} = require('discord.js');
const mysql = require('mysql2/promise');

let db;
async function initDB() {
    db = await mysql.createPool({
        host: process.env.MYSQL_HOST || 'localhost',
        user: process.env.MYSQL_USER || 'root',
        password: process.env.MYSQL_PASS || '',
        database: process.env.MYSQL_DB || 'sampbro',
        waitForConnections: true,
        connectionLimit: 10,
    });

    await db.execute(`
        CREATE TABLE IF NOT EXISTS discord_codes (
            id           INT AUTO_INCREMENT PRIMARY KEY,
            code         VARCHAR(12) NOT NULL UNIQUE,
            discord_id   VARCHAR(32) NOT NULL,
            discord_tag  VARCHAR(64) NOT NULL,
            used         TINYINT(1) NOT NULL DEFAULT 0,
            used_by_ucp  VARCHAR(64) DEFAULT NULL,
            created_at   DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
            expires_at   DATETIME NOT NULL,
            used_at      DATETIME DEFAULT NULL
        )
    `);

    console.log('[DB] Connected & table ready.');
}

function generateCode(length = 6) {
    const chars = 'ABCDEFGHJKLMNPQRSTUVWXYZ23456789';
    let code = '';
    for (let i = 0; i < length; i++) {
        code += chars.charAt(Math.floor(Math.random() * chars.length));
    }
    return code;
}

async function generateUniqueCode() {
    let code, exists = true;
    while (exists) {
        code = generateCode(6);
        const [rows] = await db.execute('SELECT id FROM discord_codes WHERE code = ?', [code]);
        exists = rows.length > 0;
    }
    return code;
}

const client = new Client({
    intents: [GatewayIntentBits.Guilds]
});

client.once('ready', () => {
    console.log(`[Bot] Logged in as ${client.user.tag}`);
    setInterval(cleanExpiredCodes, 10 * 60 * 1000);
});

async function cleanExpiredCodes() {
    try {
        const [res] = await db.execute(
            'DELETE FROM discord_codes WHERE expires_at < NOW() AND used = 0'
        );
        if (res.affectedRows > 0)
            console.log(`[Cleanup] Removed ${res.affectedRows} expired codes.`);
    } catch (e) {
        console.error('[Cleanup] Error:', e.message);
    }
}

// ─── Helper: build Component v2 reply ────────────────────────────────────────

/**
 * Build a Components v2 message payload.
 * @param {'code'|'exists'|'used'|'error'|'checkcode'|'revoke'} type
 * @param {object} data  – contextual data for each type
 */
function buildReply(type, data = {}) {
    const container = new ContainerBuilder();

    switch (type) {
        case 'code': {
            container.addTextDisplayComponents(
                new TextDisplayBuilder().setContent('## Registration Code')
            );
            container.addSeparatorComponents(
                new SeparatorBuilder().setSpacing(SeparatorSpacingSize.Small)
            );
            container.addTextDisplayComponents(
                new TextDisplayBuilder().setContent(
                    `Your unique registration code for **Invision Roleplay**:\n\`\`\`\n${data.code}\n\`\`\``
                )
            );
            container.addTextDisplayComponents(
                new TextDisplayBuilder().setContent(
                    [
                        `- Expires: <t:${data.expiresUnix}:R>`,
                        `- Single-use only — do not share this code.`,
                        `- Paste it in the **Discord Code** field when registering.`,
                    ].join('\n')
                )
            );
            break;
        }

        case 'exists': {
            container.addTextDisplayComponents(
                new TextDisplayBuilder().setContent('## Active Code Found')
            );
            container.addSeparatorComponents(
                new SeparatorBuilder().setSpacing(SeparatorSpacingSize.Small)
            );
            container.addTextDisplayComponents(
                new TextDisplayBuilder().setContent(
                    `You already have an active code:\n\`\`\`\n${data.code}\n\`\`\``
                )
            );
            container.addTextDisplayComponents(
                new TextDisplayBuilder().setContent(
                    `- Expires: <t:${data.expiresUnix}:R>\n- Use this code on the **Create Account** page.`
                )
            );
            break;
        }

        case 'used': {
            container.addTextDisplayComponents(
                new TextDisplayBuilder().setContent('## Code Already Redeemed')
            );
            container.addSeparatorComponents(
                new SeparatorBuilder().setSpacing(SeparatorSpacingSize.Small)
            );
            container.addTextDisplayComponents(
                new TextDisplayBuilder().setContent(
                    [
                        `Your previous code was already used to register an account.`,
                        data.usedByUcp ? `- Registered UCP: \`${data.usedByUcp}\`` : '',
                        data.usedAt ? `- Used at: \`${data.usedAt}\`` : '',
                        ``,
                        `If you believe this is an error, please contact an administrator.`,
                    ].filter(Boolean).join('\n')
                )
            );
            break;
        }

        case 'error': {
            container.addTextDisplayComponents(
                new TextDisplayBuilder().setContent('## Error')
            );
            container.addSeparatorComponents(
                new SeparatorBuilder().setSpacing(SeparatorSpacingSize.Small)
            );
            container.addTextDisplayComponents(
                new TextDisplayBuilder().setContent(
                    data.message || 'An unexpected error occurred. Please try again later.'
                )
            );
            break;
        }

        case 'checkcode': {
            const r = data.row;
            let statusLine;
            if (r.used) {
                statusLine = `Used — UCP: \`${r.used_by_ucp || '—'}\`, at \`${r.used_at}\``;
            } else if (new Date(r.expires_at) < new Date()) {
                statusLine = 'Expired';
            } else {
                statusLine = 'Active, not yet used';
            }

            container.addTextDisplayComponents(
                new TextDisplayBuilder().setContent('## Code Lookup')
            );
            container.addSeparatorComponents(
                new SeparatorBuilder().setSpacing(SeparatorSpacingSize.Small)
            );
            container.addTextDisplayComponents(
                new TextDisplayBuilder().setContent(
                    [
                        `**Code:** \`${r.code}\``,
                        `**Status:** ${statusLine}`,
                        `**Issued to:** ${r.discord_tag} (<@${r.discord_id}>)`,
                        `**Created:** \`${r.created_at}\``,
                        `**Expires:** \`${r.expires_at}\``,
                    ].join('\n')
                )
            );
            break;
        }

        case 'revoke': {
            container.addTextDisplayComponents(
                new TextDisplayBuilder().setContent('## Codes Revoked')
            );
            container.addSeparatorComponents(
                new SeparatorBuilder().setSpacing(SeparatorSpacingSize.Small)
            );
            container.addTextDisplayComponents(
                new TextDisplayBuilder().setContent(
                    `Removed **${data.count}** active code(s) for ${data.tag}.`
                )
            );
            break;
        }
    }

    return {
        flags: MessageFlags.Ephemeral | MessageFlags.IsComponentsV2,
        components: [container],
    };
}

// ─── /setup persistent panel ─────────────────────────────────────────────────

function buildSetupPanel() {
    const container = new ContainerBuilder();

    container.addTextDisplayComponents(
        new TextDisplayBuilder().setContent(
            '## Account Registration\nTo play on **Invision Roleplay**, you need a unique registration code linked to your Discord account.'
        )
    );
    container.addSeparatorComponents(
        new SeparatorBuilder().setSpacing(SeparatorSpacingSize.Small)
    );
    container.addTextDisplayComponents(
        new TextDisplayBuilder().setContent(
            [
                '**How it works**',
                '1. Click the button below to receive your personal code.',
                '2. Go to the server registration page.',
                '3. Paste the code in the **Discord Code** field.',
                '',
                '- Each code is single-use and tied to your Discord account.',
                '- Codes expire after 24 hours if unused.',
                '- Do not share your code with anyone.',
            ].join('\n')
        )
    );

    const row = new ActionRowBuilder().addComponents(
        new ButtonBuilder()
            .setCustomId('get_registration_code')
            .setLabel('Get Registration Code')
            .setStyle(ButtonStyle.Primary),
        new ButtonBuilder()
            .setCustomId('check_my_code')
            .setLabel('Check My Code')
            .setStyle(ButtonStyle.Secondary)
    );

    return {
        flags: MessageFlags.IsComponentsV2,
        components: [container, row],
    };
}

// ─── Interaction handler ──────────────────────────────────────────────────────

client.on('interactionCreate', async interaction => {

    // ── Button interactions ──────────────────────────────────────────────────
    if (interaction.isButton()) {
        const userId = interaction.user.id;
        const userTag = interaction.user.tag;

        if (interaction.customId === 'get_registration_code') {
            await interaction.deferReply({ ephemeral: true });
            await handleGetCode(interaction, userId, userTag);
            return;
        }

        if (interaction.customId === 'check_my_code') {
            await interaction.deferReply({ ephemeral: true });

            try {
                // Check all codes for this user (active, used, expired)
                const [rows] = await db.execute(
                    `SELECT * FROM discord_codes WHERE discord_id = ? ORDER BY created_at DESC LIMIT 1`,
                    [userId]
                );

                if (rows.length === 0) {
                    return interaction.editReply(
                        buildReply('error', { message: 'You have no registration codes yet. Click **Get Registration Code** to get one.' })
                    );
                }

                const r = rows[0];
                return interaction.editReply(buildReply('checkcode', { row: r }));
            } catch (err) {
                console.error('[check_my_code] Error:', err);
                return interaction.editReply(buildReply('error'));
            }
        }
    }

    // ── Slash commands ───────────────────────────────────────────────────────
    if (!interaction.isChatInputCommand()) return;

    // /getcode
    if (interaction.commandName === 'getcode') {
        await interaction.deferReply({ ephemeral: true });
        await handleGetCode(interaction, interaction.user.id, interaction.user.tag);
        return;
    }

    // /setup
    if (interaction.commandName === 'setup') {
        if (!interaction.member.permissions.has('Administrator')) {
            return interaction.reply(buildReply('error', { message: 'You do not have permission to use this command.' }));
        }

        await interaction.reply(buildSetupPanel());
        return;
    }

    // /checkcode
    if (interaction.commandName === 'checkcode') {
        await interaction.deferReply({ ephemeral: true });

        if (!interaction.member.permissions.has('Administrator')) {
            return interaction.editReply(buildReply('error', { message: 'You do not have permission to use this command.' }));
        }

        const code = interaction.options.getString('code').toUpperCase().trim();

        try {
            const [rows] = await db.execute('SELECT * FROM discord_codes WHERE code = ?', [code]);

            if (rows.length === 0) {
                return interaction.editReply(buildReply('error', { message: `Code \`${code}\` not found.` }));
            }

            return interaction.editReply(buildReply('checkcode', { row: rows[0] }));
        } catch (err) {
            console.error('[checkcode] Error:', err);
            return interaction.editReply(buildReply('error'));
        }
    }

    // /revokeall
    if (interaction.commandName === 'revokeall') {
        await interaction.deferReply({ ephemeral: true });

        if (!interaction.member.permissions.has('Administrator')) {
            return interaction.editReply(buildReply('error', { message: 'You do not have permission to use this command.' }));
        }

        const target = interaction.options.getUser('user');

        try {
            const [res] = await db.execute(
                'DELETE FROM discord_codes WHERE discord_id = ? AND used = 0',
                [target.id]
            );
            return interaction.editReply(buildReply('revoke', { count: res.affectedRows, tag: target.tag }));
        } catch (err) {
            console.error('[revokeall] Error:', err);
            return interaction.editReply(buildReply('error'));
        }
    }
});

// ─── Core getcode logic (shared between button & slash) ───────────────────────

async function handleGetCode(interaction, userId, userTag) {
    const expireHours = parseInt(process.env.CODE_EXPIRE_HOURS || '24');

    try {
        // 1. Check if user has a USED code (account already registered)
        const [usedRows] = await db.execute(
            `SELECT code, used_by_ucp, used_at
             FROM discord_codes
             WHERE discord_id = ? AND used = 1
             ORDER BY used_at DESC LIMIT 1`,
            [userId]
        );

        if (usedRows.length > 0) {
            const u = usedRows[0];
            return interaction.editReply(buildReply('used', {
                usedByUcp: u.used_by_ucp,
                usedAt: u.used_at,
            }));
        }

        // 2. Check if user has an ACTIVE (unused, non-expired) code
        const [activeRows] = await db.execute(
            `SELECT code, expires_at
             FROM discord_codes
             WHERE discord_id = ? AND used = 0 AND expires_at > NOW()`,
            [userId]
        );

        if (activeRows.length > 0) {
            const row = activeRows[0];
            const expiresUnix = Math.floor(new Date(row.expires_at).getTime() / 1000);
            return interaction.editReply(buildReply('exists', { code: row.code, expiresUnix }));
        }

        // 3. Generate a fresh code
        const code = await generateUniqueCode();
        const expiresAt = new Date(Date.now() + expireHours * 60 * 60 * 1000);

        await db.execute(
            'INSERT INTO discord_codes (code, discord_id, discord_tag, expires_at) VALUES (?, ?, ?, ?)',
            [code, userId, userTag, expiresAt]
        );

        const expiresUnix = Math.floor(expiresAt.getTime() / 1000);
        return interaction.editReply(buildReply('code', { code, expiresUnix }));

    } catch (err) {
        console.error('[handleGetCode] Error:', err);
        return interaction.editReply(buildReply('error'));
    }
}

// ─── Register commands ────────────────────────────────────────────────────────

async function registerCommands() {
    const commands = [
        new SlashCommandBuilder()
            .setName('setup')
            .setDescription('[Admin] Post the registration panel in this channel'),

        new SlashCommandBuilder()
            .setName('getcode')
            .setDescription('Get your registration code for Invision Roleplay'),

        new SlashCommandBuilder()
            .setName('checkcode')
            .setDescription('[Admin] Check the status of a registration code')
            .addStringOption(opt =>
                opt.setName('code').setDescription('Code to look up').setRequired(true)
            ),

        new SlashCommandBuilder()
            .setName('revokeall')
            .setDescription('[Admin] Delete all active codes for a user')
            .addUserOption(opt =>
                opt.setName('user').setDescription('Target Discord user').setRequired(true)
            ),
    ].map(cmd => cmd.toJSON());

    const rest = new REST({ version: '10' }).setToken(process.env.DISCORD_TOKEN);

    try {
        console.log('[Bot] Registering slash commands...');
        await rest.put(
            Routes.applicationGuildCommands(
                process.env.CLIENT_ID || (await rest.get(Routes.user('@me'))).id,
                process.env.GUILD_ID
            ),
            { body: commands }
        );
        console.log('[Bot] Slash commands registered.');
    } catch (err) {
        console.error('[Bot] Failed to register commands:', err);
    }
}

// ─── Entry point ──────────────────────────────────────────────────────────────

async function main() {
    await initDB();
    await client.login(process.env.DISCORD_TOKEN);
    await registerCommands();
}

main().catch(console.error);