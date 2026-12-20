// Cloudflare Worker relay for child-activity-monitor.
//
// Holds the Telegram bot token as a Worker secret so the Windows app can reach
// Telegram without a local VPN: the app POSTs form-urlencoded Bot API requests
// to https://<worker>/telegram/<method> with an "X-Relay-Secret" header, and
// the worker forwards them to https://api.telegram.org/bot<BOT_TOKEN>/<method>.
//
// Worker variables and secrets (Settings -> Variables and Secrets):
//   BOT_TOKEN    (Secret) Telegram bot token from @BotFather
//   RELAY_SECRET (Secret) shared password also stored in telegram.json
//
// Local telegram.json:
//   {
//     "relay": { "url": "https://<worker>.<subdomain>.workers.dev", "secret": "<RELAY_SECRET>" },
//     "allowedChatIds": [178380679],
//     "dailyReportTime": "18:00"
//   }

export default {
  async fetch(request, env) {
    if (request.headers.get('X-Relay-Secret') !== env.RELAY_SECRET) {
      return new Response('forbidden', { status: 403 });
    }
    const m = new URL(request.url).pathname.match(/^\/telegram\/([A-Za-z]+)$/);
    if (!m || request.method !== 'POST') {
      return new Response('not found', { status: 404 });
    }
    const upstream = await fetch(`https://api.telegram.org/bot${env.BOT_TOKEN}/${m[1]}`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
      body: await request.text(),
    });
    return new Response(await upstream.text(), {
      status: upstream.status,
      headers: { 'Content-Type': 'application/json' },
    });
  },
};
