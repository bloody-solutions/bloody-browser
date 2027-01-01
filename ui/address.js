// Shared by the native shells. Never turn credentials or a non-web scheme into a search.
function resolveAddress(text, search = 'https://duckduckgo.com/?q=') {
  if (typeof text !== 'string') return null;
  const input = text.trim();
  if (!input || /[\x00-\x1f\x7f\ud800-\udfff]/u.test(input) || /^(?:~|\.{1,2})?[\\/]/.test(input)) {
    return null;
  }

  const prefix = input.match(/^https?:\/\//i)?.[0] || '';
  const authority = input.slice(prefix.length).split(/[/?#]/, 1)[0];
  if (/[@\\]/.test(authority)) return null;

  const looksLikeHost = /^(?:\[|localhost(?:$|:)|[^:\s]*\.)/i.test(authority);
  if (!prefix && (!looksLikeHost || /\s/.test(authority))) {
    if (/^[^:\s]+:/.test(authority)) return null;
    return search + encodeURIComponent(input);
  }

  // URL tolerates extra slashes and empty ports. Reject both before parsing.
  if (!authority || authority.endsWith(':') || /\s/.test(authority)) return null;
  try {
    const url = new URL(prefix ? input : 'https://' + input);
    const host = url.hostname.replace(/\.$/, '');
    if (!host.startsWith('[')) {
      const label = /^[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?$/;
      if (host.length > 253 || !host.split('.').every(part => label.test(part))) return null;
    }

    const loopback = host === 'localhost' || host === '[::1]' || /^127(?:\.\d+){3}$/.test(host);
    // Reparse the original text to preserve a local server's explicit port 443.
    if (!prefix && loopback) return new URL('http://' + input).href;
    return url.href;
  } catch {
    return null;
  }
}

if (typeof module !== 'undefined') module.exports = { resolveAddress };
