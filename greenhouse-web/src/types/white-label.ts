export interface WhiteLabelConfig {
  primaryColor: string;
  secondaryColor: string;
  logoUrl: string;
  companyName: string;
  faviconUrl: string;
  supportEmail: string;
  termsUrl: string;
  privacyUrl: string;
}

export interface WhiteLabelConfigDB {
  id: string;
  user_id: string;
  plan_required: string;
  config: WhiteLabelConfig;
  custom_domain: string | null;
  is_active: boolean;
  created_at: string;
  updated_at: string;
}