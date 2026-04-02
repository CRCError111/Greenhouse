'use client';

import { useQuery, useMutation, useQueryClient } from '@tanstack/react-query';
import { createClient } from '@/lib/supabase/client';
import type { Database } from '@/types/database';

type Sensor = Database['public']['Tables']['sensors']['Row'];

export function useSensors() {
  const supabase = createClient() as any;
  const queryClient = useQueryClient();

  const { data: sensors, isLoading, error } = useQuery({
    queryKey: ['sensors'],
    queryFn: async () => {
      const { data, error } = await supabase
        .from('sensors')
        .select(`
          *,
          devices (
            last_seen,
            firmware_version,
            location
          ),
          motors (
            id,
            unique_code,
            bed_number
          )
        `)
        .order('bed_number', { ascending: true });

      if (error) throw error;
      return data;
    },
  });

  const updateSensor = useMutation({
    mutationFn: async (data: { id: string; updates: Partial<Sensor> }) => {
      const { error } = await supabase
        .from('sensors')
        .update(data.updates)
        .eq('id', data.id);

      if (error) throw error;
    },
    onSuccess: () => {
      queryClient.invalidateQueries({ queryKey: ['sensors'] });
    },
  });

  const deleteSensor = useMutation({
    mutationFn: async (id: string) => {
      const { error } = await supabase
        .from('sensors')
        .delete()
        .eq('id', id);

      if (error) throw error;
    },
    onSuccess: () => {
      queryClient.invalidateQueries({ queryKey: ['sensors'] });
    },
  });

  return {
    sensors,
    isLoading,
    error,
    updateSensor,
    deleteSensor,
  };
}
