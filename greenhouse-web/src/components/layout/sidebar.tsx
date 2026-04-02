'use client';

import Link from 'next/link';
import { Stack, Text, Title } from '@mantine/core';

const links = [
  { href: '/dashboard', label: 'Сводка' },
  { href: '/sensors', label: 'Датчики' },
  { href: '/motors', label: 'Краны' },
  { href: '/settings', label: 'Настройки' },
  { href: '/billing', label: 'Тариф' },
];

export function Sidebar() {
  return (
    <aside
      style={{
        width: 260,
        padding: 24,
        borderRight: '1px solid var(--border)',
        background: 'rgba(255, 255, 255, 0.85)',
        backdropFilter: 'blur(10px)',
      }}
    >
      <Stack gap="lg">
        <div>
          <Text size="xs" c="dimmed" tt="uppercase" fw={700}>
            Greenhouse
          </Text>
          <Title order={3}>Панель управления</Title>
        </div>

        <Stack gap="sm">
          {links.map((link) => (
            <Link key={link.href} href={link.href}>
              <Text fw={500}>{link.label}</Text>
            </Link>
          ))}
        </Stack>
      </Stack>
    </aside>
  );
}
