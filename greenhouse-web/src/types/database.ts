export type Json =
  | string
  | number
  | boolean
  | null
  | { [key: string]: Json | undefined }
  | Json[];

export type Database = {
  public: {
    Tables: {
      devices: {
        Row: {
          id: string;
          user_id: string;
          unique_code: string;
          device_type: 'sensor' | 'motor';
          api_key_hash: string;
          is_active: boolean;
          last_seen: string | null;
          firmware_version: string | null;
          location: Json | null;
          created_at: string;
          updated_at: string;
        };
        Insert: {
          id?: string;
          user_id: string;
          unique_code: string;
          device_type: 'sensor' | 'motor';
          api_key_hash: string;
          is_active?: boolean;
          last_seen?: string | null;
          firmware_version?: string | null;
          location?: Json | null;
          created_at?: string;
          updated_at?: string;
        };
        Update: {
          id?: string;
          user_id?: string;
          unique_code?: string;
          device_type?: 'sensor' | 'motor';
          api_key_hash?: string;
          is_active?: boolean;
          last_seen?: string | null;
          firmware_version?: string | null;
          location?: Json | null;
          created_at?: string;
          updated_at?: string;
        };
        Relationships: [];
      };
      sensors: {
        Row: {
          id: string;
          user_id: string;
          device_id: string;
          unique_code: string;
          poll_interval_minutes: number;
          moisture_threshold: number;
          motor_id: string | null;
          bed_number: number;
          last_moisture: number | null;
          last_battery: number | null;
          created_at: string;
        };
        Insert: {
          id?: string;
          user_id: string;
          device_id: string;
          unique_code: string;
          poll_interval_minutes?: number;
          moisture_threshold?: number;
          motor_id?: string | null;
          bed_number?: number;
          last_moisture?: number | null;
          last_battery?: number | null;
          created_at?: string;
        };
        Update: {
          id?: string;
          user_id?: string;
          device_id?: string;
          unique_code?: string;
          poll_interval_minutes?: number;
          moisture_threshold?: number;
          motor_id?: string | null;
          bed_number?: number;
          last_moisture?: number | null;
          last_battery?: number | null;
          created_at?: string;
        };
        Relationships: [];
      };
      motors: {
        Row: {
          id: string;
          user_id: string;
          device_id: string;
          unique_code: string;
          open_time_seconds: number;
          bed_number: number;
          is_valve_open: boolean;
          last_action: string | null;
          created_at: string;
        };
        Insert: {
          id?: string;
          user_id: string;
          device_id: string;
          unique_code: string;
          open_time_seconds?: number;
          bed_number?: number;
          is_valve_open?: boolean;
          last_action?: string | null;
          created_at?: string;
        };
        Update: {
          id?: string;
          user_id?: string;
          device_id?: string;
          unique_code?: string;
          open_time_seconds?: number;
          bed_number?: number;
          is_valve_open?: boolean;
          last_action?: string | null;
          created_at?: string;
        };
        Relationships: [];
      };
      telemetry: {
        Row: {
          id: string;
          sensor_id: string;
          moisture: number;
          battery: number | null;
          packet_number: number | null;
          received_at: string;
        };
        Insert: {
          id?: string;
          sensor_id: string;
          moisture: number;
          battery?: number | null;
          packet_number?: number | null;
          received_at?: string;
        };
        Update: {
          id?: string;
          sensor_id?: string;
          moisture?: number;
          battery?: number | null;
          packet_number?: number | null;
          received_at?: string;
        };
        Relationships: [];
      };
      events: {
        Row: {
          id: string;
          user_id: string | null;
          sensor_id: string | null;
          motor_id: string | null;
          event_type: string;
          message: string | null;
          metadata: Json | null;
          created_at: string;
        };
        Insert: {
          id?: string;
          user_id?: string | null;
          sensor_id?: string | null;
          motor_id?: string | null;
          event_type: string;
          message?: string | null;
          metadata?: Json | null;
          created_at?: string;
        };
        Update: {
          id?: string;
          user_id?: string | null;
          sensor_id?: string | null;
          motor_id?: string | null;
          event_type?: string;
          message?: string | null;
          metadata?: Json | null;
          created_at?: string;
        };
        Relationships: [];
      };
      subscriptions: {
        Row: {
          id: string;
          user_id: string;
          plan: 'free' | 'pro' | 'business' | 'enterprise';
          devices_limit: number;
          telemetry_retention_days: number;
          stripe_customer_id: string | null;
          is_active: boolean;
          created_at: string;
          updated_at: string;
        };
        Insert: {
          id?: string;
          user_id: string;
          plan?: 'free' | 'pro' | 'business' | 'enterprise';
          devices_limit?: number;
          telemetry_retention_days?: number;
          stripe_customer_id?: string | null;
          is_active?: boolean;
          created_at?: string;
          updated_at?: string;
        };
        Update: {
          id?: string;
          user_id?: string;
          plan?: 'free' | 'pro' | 'business' | 'enterprise';
          devices_limit?: number;
          telemetry_retention_days?: number;
          stripe_customer_id?: string | null;
          is_active?: boolean;
          created_at?: string;
          updated_at?: string;
        };
        Relationships: [];
      };
      device_registration_tokens: {
        Row: {
          id: string;
          token: string;
          user_id: string;
          device_type: 'sensor' | 'motor';
          expires_at: string;
          used: boolean;
          created_at: string;
        };
        Insert: {
          id?: string;
          token: string;
          user_id: string;
          device_type: 'sensor' | 'motor';
          expires_at: string;
          used?: boolean;
          created_at?: string;
        };
        Update: {
          id?: string;
          token?: string;
          user_id?: string;
          device_type?: 'sensor' | 'motor';
          expires_at?: string;
          used?: boolean;
          created_at?: string;
        };
        Relationships: [];
      };
      firmware_releases: {
        Row: {
          id: string;
          version: string;
          device_type: 'sensor' | 'motor' | 'main' | null;
          binary_url: string;
          binary_hash: string;
          release_notes: string | null;
          min_current_version: string | null;
          is_stable: boolean;
          created_at: string;
        };
        Insert: {
          id?: string;
          version: string;
          device_type?: 'sensor' | 'motor' | 'main' | null;
          binary_url: string;
          binary_hash: string;
          release_notes?: string | null;
          min_current_version?: string | null;
          is_stable?: boolean;
          created_at?: string;
        };
        Update: {
          id?: string;
          version?: string;
          device_type?: 'sensor' | 'motor' | 'main' | null;
          binary_url?: string;
          binary_hash?: string;
          release_notes?: string | null;
          min_current_version?: string | null;
          is_stable?: boolean;
          created_at?: string;
        };
        Relationships: [];
      };
      white_label_configs: {
        Row: {
          id: string;
          user_id: string;
          plan_required: string;
          config: Json;
          custom_domain: string | null;
          is_active: boolean;
          created_at: string;
          updated_at: string;
        };
        Insert: {
          id?: string;
          user_id: string;
          plan_required?: string;
          config?: Json;
          custom_domain?: string | null;
          is_active?: boolean;
          created_at?: string;
          updated_at?: string;
        };
        Update: {
          id?: string;
          user_id?: string;
          plan_required?: string;
          config?: Json;
          custom_domain?: string | null;
          is_active?: boolean;
          created_at?: string;
          updated_at?: string;
        };
        Relationships: [];
      };
    };
    Views: Record<string, never>;
    Functions: Record<string, never>;
    Enums: Record<string, never>;
    CompositeTypes: Record<string, never>;
  };
};
