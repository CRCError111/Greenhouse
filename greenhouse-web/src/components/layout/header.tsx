'use client';

import { Group, Text, Title } from '@mantine/core';
import type { User } from '@supabase/supabase-js';

export function Header({ user }: { user: User }) {
  return (
    <header
      style={{
        padding: '20px 24px',
        borderBottom: '1px solid var(--border)',
        background: 'rgba(255, 255, 255, 0.8)',
        backdropFilter: 'blur(10px)',
      }}
    >
      <Group justify="space-between">
        <div>
          <Text size="xs" c="dimmed" tt="uppercase" fw={700}>
            Аккаунт
          </Text>
          <Title order={4}>Умная теплица</Title>
        </div>
        <Text size="sm">{user.email ?? user.id}</Text>
      </Group>
    </header>
  );
}
