'use client';

import { createContext, useContext, useEffect, useState } from 'react';
import { MantineProvider, createTheme, type MantineColorsTuple } from '@mantine/core';
import type { WhiteLabelConfig } from '@/types/white-label';

const DEFAULT_CONFIG: WhiteLabelConfig = {
  primaryColor: '#4CAF50',
  secondaryColor: '#2E7D32',
  logoUrl: '/logos/default.svg',
  companyName: 'Умная Теплица',
  faviconUrl: '/favicon.ico',
  supportEmail: 'support@greenhouse.app',
  termsUrl: '/terms',
  privacyUrl: '/privacy',
};

const WhiteLabelContext = createContext<WhiteLabelConfig>(DEFAULT_CONFIG);

export function useWhiteLabel() {
  return useContext(WhiteLabelContext);
}

function hexToMantineColor(hex: string): MantineColorsTuple {
  // Конвертация HEX в Mantine colors tuple
  // Упрощённая реализация
  return [
    hex, hex, hex, hex, hex, hex, hex, hex, hex, hex
  ] as MantineColorsTuple;
}

export function WhiteLabelProvider({
  userId,
  children,
}: {
  userId: string;
  children: React.ReactNode;
}) {
  const [config, setConfig] = useState<WhiteLabelConfig>(DEFAULT_CONFIG);
  const [loading, setLoading] = useState(true);

  useEffect(() => {
    async function loadConfig() {
      try {
        const response = await fetch(`/api/white-label?user_id=${userId}`);
        if (response.ok) {
          const data = await response.json();
          setConfig({ ...DEFAULT_CONFIG, ...data.config });
        }
      } catch (error) {
        console.error('Error loading white-label config:', error);
      } finally {
        setLoading(false);
      }
    }

    loadConfig();
  }, [userId]);

  if (loading) {
    return <div>Loading...</div>;
  }

  const theme = createTheme({
    primaryColor: 'custom',
    colors: {
      custom: hexToMantineColor(config.primaryColor),
    },
    fontFamily: 'Inter, sans-serif',
    headings: {
      fontFamily: 'Inter, sans-serif',
    },
  });

  return (
    <WhiteLabelContext.Provider value={config}>
      <MantineProvider theme={theme}>
        {children}
      </MantineProvider>
    </WhiteLabelContext.Provider>
  );
}