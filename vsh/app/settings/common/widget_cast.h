/*
 * A widget as one of a type, or NULL when it is absent or of another. The expression is evaluated
 * again each time it is needed: a lookup is done up to three times.
 */
#ifndef VSH_APP_SETTINGS_WIDGET_CAST_H
#define VSH_APP_SETTINGS_WIDGET_CAST_H

#define SETTINGS_WIDGET_CAST(Type, expr) \
	(((expr) != NULL && (expr)->IsInherit(Type::TypeName())) ? static_cast<Type *>(expr) : NULL)

#endif /* VSH_APP_SETTINGS_WIDGET_CAST_H */
