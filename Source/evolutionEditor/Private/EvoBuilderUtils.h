// Evolution — reflection helpers to set Blueprint defaults (protected members included).

#pragma once

#include "CoreMinimal.h"
#include "UObject/UnrealType.h"

namespace EvoBuilder
{
	inline bool SetObject(UObject* Object, FName Name, UObject* Value)
	{
		FObjectPropertyBase* Property = Object ? FindFProperty<FObjectPropertyBase>(Object->GetClass(), Name) : nullptr;
		if (!Property)
		{
			UE_LOG(LogTemp, Error, TEXT("Evolution builder: no object property %s on %s"), *Name.ToString(), Object ? *Object->GetClass()->GetName() : TEXT("null"));
			return false;
		}
		Property->SetObjectPropertyValue_InContainer(Object, Value);
		return true;
	}

	inline bool SetBool(UObject* Object, FName Name, bool bValue)
	{
		FBoolProperty* Property = Object ? FindFProperty<FBoolProperty>(Object->GetClass(), Name) : nullptr;
		if (!Property)
		{
			UE_LOG(LogTemp, Error, TEXT("Evolution builder: no bool property %s"), *Name.ToString());
			return false;
		}
		Property->SetPropertyValue_InContainer(Object, bValue);
		return true;
	}

	template <typename T>
	bool SetValue(UObject* Object, FName Name, const T& Value)
	{
		FProperty* Property = Object ? FindFProperty<FProperty>(Object->GetClass(), Name) : nullptr;
		if (!Property || Property->GetElementSize() != sizeof(T))
		{
			UE_LOG(LogTemp, Error, TEXT("Evolution builder: no compatible property %s"), *Name.ToString());
			return false;
		}
		*Property->ContainerPtrToValuePtr<T>(Object) = Value;
		return true;
	}

	template <typename T>
	T* Component(UObject* DefaultObject, FName Name)
	{
		T* Found = DefaultObject ? Cast<T>(DefaultObject->GetDefaultSubobjectByName(Name)) : nullptr;
		if (!Found)
		{
			UE_LOG(LogTemp, Error, TEXT("Evolution builder: no component %s"), *Name.ToString());
		}
		return Found;
	}
}
