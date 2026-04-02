import { createAdminClient } from '@/lib/supabase/server';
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

export async function getWhiteLabelConfig(host: string): Promise<WhiteLabelConfig> {
  try {
    const supabase = createAdminClient() as any;
    
    // Извлекаем домен без поддомена
    const domain = host.split(':')[0];
    
    const { data, error } = await supabase
      .from('white_label_configs')
      .select('config')
      .eq('custom_domain', domain)
      .eq('is_active', true)
      .single();

    if (error || !data) {
      return DEFAULT_CONFIG;
    }

    return {
      ...DEFAULT_CONFIG,
      ...(data.config as WhiteLabelConfig),
    };
  } catch (error) {
    console.error('Error loading white-label config:', error);
    return DEFAULT_CONFIG;
  }
}

export async function getWhiteLabelConfigByUserId(userId: string): Promise<WhiteLabelConfig> {
  try {
    const supabase = createAdminClient() as any;
    
    const { data, error } = await supabase
      .from('white_label_configs')
      .select('config')
      .eq('user_id', userId)
      .eq('is_active', true)
      .single();

    if (error || !data) {
      return DEFAULT_CONFIG;
    }

    return {
      ...DEFAULT_CONFIG,
      ...(data.config as WhiteLabelConfig),
    };
  } catch (error) {
    console.error('Error loading white-label config:', error);
    return DEFAULT_CONFIG;
  }
}
