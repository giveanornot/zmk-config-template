"""Add branch-only diagnostics to the pinned Zephyr source, without changing logic."""
import hashlib
import pathlib
import sys

path = pathlib.Path(sys.argv[1])
text = path.read_text()
expected = '4ea8cb82822359e45e4f44f2ce8e99d62c2b74a0cce31761c3130315ea21aa6c'
if hashlib.sha256(text.encode()).hexdigest() != expected:
    raise SystemExit('Zephyr SMP source differs from the pinned revision')

def section(src, start, end):
    a = src.index(start)
    b = src.index(end, a)
    return a, b, src[a:b]

a, b, block = section(text, 'static bool update_keys_check(', '\n#ifndef CONFIG_BT_SMP_OOB_LEGACY_PAIR_ONLY')
labels = ['legacy_pairing_disabled', 'legacy_oob_required', 'existing_key_size_stronger',
          'existing_secure_connection_stronger', 'existing_authenticated_pairing_stronger',
          'existing_bond_overwrite_disallowed']
if block.count('return false;') != len(labels):
    raise SystemExit('unexpected existing-bond check structure')
for label in labels:
    block = block.replace('return false;', f'LOG_WRN("LILY58_DIAG bond_check:{label}");\n\t\treturn false;', 1)
    # Avoid replacing a previously modified return in the next iteration.
    block = block.replace('return false;', 'return LILY58_DIAG_FALSE;', 1)
block = block.replace('return LILY58_DIAG_FALSE;', 'return false;')
text = text[:a] + block + text[b:]

a, b, block = section(text, 'static uint8_t smp_pairing_req(struct bt_smp *smp, struct net_buf *buf)\n{', '\n#else\nstatic uint8_t smp_pairing_req')
replacements = [
 ('if (!update_keys_check(smp, conn->le.keys)) {\n\t\treturn BT_SMP_ERR_AUTH_REQUIREMENTS;',
  'if (!update_keys_check(smp, conn->le.keys)) {\n\t\tLOG_WRN("LILY58_DIAG reject:bond_check");\n\t\treturn BT_SMP_ERR_AUTH_REQUIREMENTS;'),
 ('err = remote_sec_level_reachable(smp);\n\tif (err) {\n\t\treturn err;',
  'err = remote_sec_level_reachable(smp);\n\tif (err) {\n\t\tLOG_WRN("LILY58_DIAG reject:security_level err=%u", err);\n\t\treturn err;'),
 ('if (!atomic_test_bit(smp->flags, SMP_FLAG_SC)) {\n#if defined(CONFIG_BT_SMP_SC_PAIR_ONLY)\n\t\treturn BT_SMP_ERR_AUTH_REQUIREMENTS;',
  'if (!atomic_test_bit(smp->flags, SMP_FLAG_SC)) {\n#if defined(CONFIG_BT_SMP_SC_PAIR_ONLY)\n\t\tLOG_WRN("LILY58_DIAG reject:secure_connections_not_negotiated");\n\t\treturn BT_SMP_ERR_AUTH_REQUIREMENTS;'),
]
for old, new in replacements:
    if block.count(old) != 1:
        raise SystemExit('expected pairing branch not found uniquely')
    block = block.replace(old, new, 1)
text = text[:a] + block + text[b:]
path.write_text(text)
print('Lily58 branch-only pairing diagnostics enabled')
