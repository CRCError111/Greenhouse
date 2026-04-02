import { getRequestConfig } from 'next-intl/server';
import { i18nConfig, isValidLocale } from './config';

export default getRequestConfig(async ({ requestLocale }) => {
  let locale = await requestLocale;
  
  if (!locale || !isValidLocale(locale)) {
    locale = i18nConfig.defaultLocale;
  }

  return {
    locale,
    messages: (await import(`../../../messages/${locale}.json`)).default,
  };
});