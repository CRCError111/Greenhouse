CREATE TABLE device_registration_tokens (
  id UUID PRIMARY KEY DEFAULT gen_random_uuid(),
  token VARCHAR(64) UNIQUE NOT NULL,
  user_id UUID REFERENCES auth.users(id) NOT NULL,
  device_type VARCHAR(20) NOT NULL CHECK (device_type IN ('sensor', 'motor')),
  expires_at TIMESTAMPTZ NOT NULL,
  used BOOLEAN DEFAULT false,
  created_at TIMESTAMPTZ DEFAULT NOW()
);

CREATE INDEX idx_device_registration_tokens_token
  ON device_registration_tokens(token)
  WHERE used = false;

ALTER TABLE device_registration_tokens ENABLE ROW LEVEL SECURITY;

CREATE POLICY "Users can view their own tokens"
  ON device_registration_tokens FOR SELECT
  USING (auth.uid() = user_id);

CREATE POLICY "Service role can insert tokens"
  ON device_registration_tokens FOR INSERT
  WITH CHECK (auth.jwt() ->> 'role' = 'service_role');

CREATE POLICY "Service role can update tokens"
  ON device_registration_tokens FOR UPDATE
  USING (auth.jwt() ->> 'role' = 'service_role')
  WITH CHECK (auth.jwt() ->> 'role' = 'service_role');

CREATE OR REPLACE FUNCTION check_device_limit(user_uuid UUID)
RETURNS BOOLEAN AS $$
DECLARE
  current_count INTEGER;
  limit_count INTEGER;
BEGIN
  SELECT COUNT(*) INTO current_count
  FROM devices
  WHERE user_id = user_uuid AND is_active = true;

  SELECT COALESCE(devices_limit, 3) INTO limit_count
  FROM subscriptions
  WHERE user_id = user_uuid AND is_active = true;

  RETURN current_count < limit_count;
END;
$$ LANGUAGE plpgsql SECURITY DEFINER;

CREATE TABLE firmware_releases (
  id UUID PRIMARY KEY DEFAULT gen_random_uuid(),
  version VARCHAR(20) UNIQUE NOT NULL,
  device_type VARCHAR(20) CHECK (device_type IN ('sensor', 'motor', 'main')),
  binary_url TEXT NOT NULL,
  binary_hash VARCHAR(255) NOT NULL,
  release_notes TEXT,
  min_current_version VARCHAR(20),
  is_stable BOOLEAN DEFAULT true,
  created_at TIMESTAMPTZ DEFAULT NOW()
);

CREATE INDEX idx_firmware_releases_device_type
  ON firmware_releases(device_type, version DESC);

ALTER TABLE firmware_releases ENABLE ROW LEVEL SECURITY;

CREATE POLICY "Anyone can view firmware releases"
  ON firmware_releases FOR SELECT
  USING (true);

CREATE POLICY "Service role can insert firmware releases"
  ON firmware_releases FOR INSERT
  WITH CHECK (auth.jwt() ->> 'role' = 'service_role');

CREATE POLICY "Service role can update firmware releases"
  ON firmware_releases FOR UPDATE
  USING (auth.jwt() ->> 'role' = 'service_role')
  WITH CHECK (auth.jwt() ->> 'role' = 'service_role');

CREATE POLICY "Service role can delete firmware releases"
  ON firmware_releases FOR DELETE
  USING (auth.jwt() ->> 'role' = 'service_role');
