const test = require('node:test');
const assert = require('node:assert/strict');
const { resolveAddress } = require('../ui/address.js');

test('web addresses use HTTPS by default and respect explicit schemes', () => {
  for (const [input, expected] of [
    ['  example.org  ', 'https://example.org/'],
    ['example.org:8080/a?b=1#c', 'https://example.org:8080/a?b=1#c'],
    ['example.org/a b', 'https://example.org/a%20b'],
    ['https://example.org/a%2Fb', 'https://example.org/a%2Fb'],
    ['münich.de/café', 'https://xn--mnich-kva.de/caf%C3%A9'],
    ['HTTP://example.org', 'http://example.org/'],
    ['https://intranet', 'https://intranet/'],
    ['localhost.example.org', 'https://localhost.example.org/'],
    ['127.example.com', 'https://127.example.com/'],
    ['[2001:db8::1]', 'https://[2001:db8::1]/'],
    ['https://localhost:443', 'https://localhost/'],
  ]) assert.equal(resolveAddress(input), expected, input);
});

test('loopback addresses default to HTTP and preserve non-default ports', () => {
  for (const [input, expected] of [
    ['localhost', 'http://localhost/'],
    ['localhost:8080/page', 'http://localhost:8080/page'],
    ['LOCALHOST:4200', 'http://localhost:4200/'],
    ['localhost:443', 'http://localhost:443/'],
    ['127.0.0.2:3000', 'http://127.0.0.2:3000/'],
    ['[::1]:8000', 'http://[::1]:8000/'],
    ['[0:0:0:0:0:0:0:1]', 'http://[::1]/'],
  ]) assert.equal(resolveAddress(input), expected, input);
});

test('queries escape reserved characters and Unicode', () => {
  for (const [input, query] of [
    ['linux', 'linux'],
    ['  C++ & café? ', 'C%2B%2B%20%26%20caf%C3%A9%3F'],
    ['find example.org', 'find%20example.org'],
    ['C# basics', 'C%23%20basics'],
    ['🚲', '%F0%9F%9A%B2'],
  ]) assert.equal(resolveAddress(input), 'https://duckduckgo.com/?q=' + query, input);
});

test('invalid addresses, credentials and non-web schemes never become searches', () => {
  for (const input of [
    null, undefined, '', '  \t ', '\ud800', 'example.org\nsecret',
    'http://', 'https:///bad', 'https://foo bar', 'https://a%2Fb.com',
    'https://a%40b.com', 'https://a.com:', 'localhost:abc', 'x.org:65536',
    'http://user:pass@example.org', 'user:pass@example.org', 'user@example.org',
    'https://name@host', '127.0.0.1@evil.org', 'https://@host',
    'javascript:alert(1)', 'JaVaScRiPt:alert(document.domain)', 'file:///etc/hosts',
    '/etc/hosts', '~/secret', '../file', 'C:\\Users', 'custom://secret.org',
    'ftp://example.org', 'data:text/html,test', 'https://[::1', 'foo..bar',
    '999.0.0.1', 'https://bad-.name', 'https://-bad.name', 'a'.repeat(64) + '.org',
  ]) assert.equal(resolveAddress(input), null, String(input));
});
