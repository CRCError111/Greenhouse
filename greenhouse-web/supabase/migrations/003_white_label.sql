CREATE TABLE white_label_configs (
  id UUID PRIMARY KEY DEFAULT gen_random_uuid(),
  user_id UUID REFERENCES auth.users(id) UNIQUE NOT NULL,
  plan_required VARCHAR(20) DEFAULT 'business',
  config JSONB NOT NULL DEFAULT '{}'::jsonb,
  custom_domain VARCHAR(255) UNIQUE,
  is_active BOOLEAN DEFAULT false,
  created_at TIMESTAMPTZ DEFAULT NOW(),
  updated_at TIMESTAMPTZ DEFAULT NOW()
);

CREATE INDEX idx_white_label_configs_domain
  ON white_label_configs(custom_domain)
  WHERE is_active = true;

ALTER TABLE white_label_configs ENABLE ROW LEVEL SECURITY;

CREATE POLICY "Users can view their own white-label config"
  ON white_label_configs FOR SELECT
  USING (auth.uid() = user_id);

CREATE POLICY "Users can update their own white-label config"
  ON white_label_configs FOR UPDATE
  USING (auth.uid() = user_id)
  WITH CHECK (auth.uid() = user_id);

CREATE POLICY "Service role can select white-label configs"
  ON white_label_configs FOR SELECT
  USING (auth.jwt() ->> 'role' = 'service_role');

CREATE POLICY "Service role can insert white-label configs"
  ON white_label_configs FOR INSERT
  WITH CHECK (auth.jwt() ->> 'role' = 'service_role');

CREATE POLICY "Service role can update white-label configs"
  ON white_label_configs FOR UPDATE
  USING (auth.jwt() ->> 'role' = 'service_role')
  WITH CHECK (auth.jwt() ->> 'role' = 'service_role');

CREATE POLICY "Service role can delete white-label configs"
  ON white_label_configs FOR DELETE
  USING (auth.jwt() ->> 'role' = 'service_role');

CREATE TRIGGER update_white_label_configs_updated_at
  BEFORE UPDATE ON white_label_configs
  FOR EACH ROW
  EXECUTE FUNCTION update_updated_at_column();
