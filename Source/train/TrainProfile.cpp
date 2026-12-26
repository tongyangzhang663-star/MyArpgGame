#include "TrainProfile.h"
#include "TrainQuality.h"
#include "TrainGameData.h"
#include "CoreGlobals.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Dom/JsonObject.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
	void LogWarnings(const TArray<FString>& Warnings)
	{
		for (const FString& W : Warnings)
		{
			UE_LOG(LogTemp, Warning, TEXT("%s"), *W);
		}
	}

	FString JsonNumToString(const TSharedPtr<FJsonValue>& Value)
	{
		if (!Value.IsValid())
		{
			return FString();
		}
		if (Value->Type == EJson::String)
		{
			return Value->AsString();
		}
		if (Value->Type == EJson::Number)
		{
			return FString::SanitizeFloat(Value->AsNumber());
		}
		return FString();
	}

	TArray<TSharedPtr<FJsonValue>> StringArrayToJson(const TArray<FString>& In)
	{
		TArray<TSharedPtr<FJsonValue>> Out;
		for (const FString& S : In)
		{
			Out.Add(MakeShared<FJsonValueString>(S));
		}
		return Out;
	}

	TArray<TSharedPtr<FJsonValue>> SlotArrayToJson(const TArray<FString>& In)
	{
		TArray<TSharedPtr<FJsonValue>> Out;
		for (const FString& S : In)
		{
			if (S.IsEmpty())
			{
				Out.Add(MakeShared<FJsonValueNull>());
			}
			else
			{
				Out.Add(MakeShared<FJsonValueString>(S));
			}
		}
		return Out;
	}

	const TCHAR* const GSlotKeys[TrainEquipmentSlotCount] = { TEXT("Head"), TEXT("Chest"), TEXT("Legs"), TEXT("Feet"), TEXT("Accessory") };
	const TCHAR* const GSlotNames[TrainEquipmentSlotCount] = { TEXT("头甲"), TEXT("上衣"), TEXT("裤子"), TEXT("鞋子"), TEXT("饰品") };

	void AddWarn(TArray<FString>& Warnings, const FString& Msg)
	{
		Warnings.Add(FString::Printf(TEXT("[TrainProfile] 警告：%s"), *Msg));
	}

	FString MakeUniqueId(const TCHAR* Prefix, const TSet<FString>& Used)
	{
		for (int32 Attempt = 0; Attempt < 10000; ++Attempt)
		{
			const FString Id = FString::Printf(TEXT("%s-%08x"), Prefix, static_cast<uint32>(FMath::Rand()) & 0xffffffffu);
			if (!Used.Contains(Id))
			{
				return Id;
			}
		}
		return FString::Printf(TEXT("%s-%08x%08x"), Prefix, static_cast<uint32>(FMath::Rand()), static_cast<uint32>(FMath::Rand()));
	}

	const TCHAR* IdPrefixForKind(const TCHAR* Kind)
	{
		if (FCString::Stricmp(Kind, TEXT("Gem")) == 0) { return TEXT("Gem"); }
		if (FCString::Stricmp(Kind, TEXT("Rune")) == 0) { return TEXT("Rune"); }
		return TEXT("Eq");
	}

	bool IsKnownItemKind(const FString& Kind)
	{
		return Kind.Equals(TEXT("Equipment"), ESearchCase::IgnoreCase)
			|| Kind.Equals(TEXT("Gem"), ESearchCase::IgnoreCase)
			|| Kind.Equals(TEXT("Rune"), ESearchCase::IgnoreCase);
	}

	FString NormalizeKind(const FString& Kind)
	{
		if (Kind.Equals(TEXT("Gem"), ESearchCase::IgnoreCase)) { return TEXT("Gem"); }
		if (Kind.Equals(TEXT("Rune"), ESearchCase::IgnoreCase)) { return TEXT("Rune"); }
		return TEXT("Equipment");
	}

	TSharedPtr<FJsonValue> ItemToJsonValue(const FTrainProfileItem& Item)
	{
		if (Item.InstanceId.IsEmpty())
		{
			return MakeShared<FJsonValueNull>();
		}
		TSharedRef<FJsonObject> Obj = MakeShared<FJsonObject>();
		Obj->SetStringField(TEXT("kind"), Item.Kind);
		Obj->SetStringField(TEXT("instanceId"), Item.InstanceId);
		Obj->SetStringField(TEXT("definitionId"), Item.DefinitionId);
		if (Item.IsKind(TEXT("Equipment")))
		{
			Obj->SetNumberField(TEXT("gloryLevel"), Item.GloryLevel);
			Obj->SetNumberField(TEXT("affixLevel"), Item.AffixLevel);
			Obj->SetNumberField(TEXT("affixValue"), Item.AffixValue);
			if (Item.Gem.IsEmpty())
			{
				Obj->SetField(TEXT("gem"), MakeShared<FJsonValueNull>());
			}
			else
			{
				Obj->SetStringField(TEXT("gem"), Item.Gem);
			}
		}
		return MakeShared<FJsonValueObject>(Obj);
	}

	TArray<TSharedPtr<FJsonValue>> ItemsToJsonArray(const TArray<FTrainProfileItem>& Items, bool bAllowNull)
	{
		TArray<TSharedPtr<FJsonValue>> Out;
		for (const FTrainProfileItem& Item : Items)
		{
			if (Item.InstanceId.IsEmpty())
			{
				if (bAllowNull)
				{
					Out.Add(MakeShared<FJsonValueNull>());
				}
				continue;
			}
			Out.Add(ItemToJsonValue(Item));
		}
		return Out;
	}

	TArray<TSharedPtr<FJsonValue>> MailboxToJsonArray(const TArray<FTrainProfileMail>& Mails)
	{
		TArray<TSharedPtr<FJsonValue>> Out;
		for (const FTrainProfileMail& Mail : Mails)
		{
			TSharedRef<FJsonObject> Obj = MakeShared<FJsonObject>();
			Obj->SetStringField(TEXT("mailId"), Mail.MailId);
			Obj->SetStringField(TEXT("subject"), Mail.Subject);
			Obj->SetStringField(TEXT("body"), Mail.Body);
			Obj->SetArrayField(TEXT("attachments"), ItemsToJsonArray(Mail.Attachments, false));
			Obj->SetNumberField(TEXT("createdAt"), static_cast<double>(Mail.CreatedAt));
			Obj->SetNumberField(TEXT("expiresAt"), static_cast<double>(Mail.ExpiresAt));
			Out.Add(MakeShared<FJsonValueObject>(Obj));
		}
		return Out;
	}

	bool ParseItemObject(const TSharedPtr<FJsonObject>& Obj, FTrainProfileItem& OutItem, FString& OutProblem)
	{
		OutItem = FTrainProfileItem();
		if (!Obj.IsValid())
		{
			OutProblem = TEXT("物品不是对象");
			return false;
		}
		if (!Obj->TryGetStringField(TEXT("kind"), OutItem.Kind) || OutItem.Kind.IsEmpty())
		{
			OutProblem = TEXT("物品缺少 kind");
			return false;
		}
		if (!IsKnownItemKind(OutItem.Kind))
		{
			OutProblem = FString::Printf(TEXT("物品 kind 非法：%s"), *OutItem.Kind);
			return false;
		}
		OutItem.Kind = NormalizeKind(OutItem.Kind);
		if (!Obj->TryGetStringField(TEXT("instanceId"), OutItem.InstanceId) || OutItem.InstanceId.IsEmpty())
		{
			OutProblem = TEXT("物品缺少 instanceId");
			return false;
		}
		if (!Obj->TryGetStringField(TEXT("definitionId"), OutItem.DefinitionId) || OutItem.DefinitionId.IsEmpty())
		{
			OutProblem = TEXT("物品缺少 definitionId");
			return false;
		}
		if (OutItem.IsKind(TEXT("Equipment")))
		{
			double Num = 0.0;
			if (Obj->TryGetNumberField(TEXT("gloryLevel"), Num)) { OutItem.GloryLevel = static_cast<int32>(Num); }
			if (Obj->TryGetNumberField(TEXT("affixLevel"), Num)) { OutItem.AffixLevel = static_cast<int32>(Num); }
			if (Obj->TryGetNumberField(TEXT("affixValue"), Num)) { OutItem.AffixValue = static_cast<float>(Num); }
			FString GemStr;
			if (Obj->TryGetStringField(TEXT("gem"), GemStr)) { OutItem.Gem = GemStr; }
			else { OutItem.Gem.Reset(); }
		}
		return true;
	}

	FString SerializeItemArray(const TArray<FTrainProfileItem>& Items, bool bAllowNull)
	{
		FString Result;
		const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Result);
		FJsonSerializer::Serialize(ItemsToJsonArray(Items, bAllowNull), Writer);
		return Result;
	}
}

const TCHAR* TrainEquipmentSlotKey(int32 Index)
{
	return (Index >= 0 && Index < TrainEquipmentSlotCount) ? GSlotKeys[Index] : TEXT("");
}

const TCHAR* TrainEquipmentSlotDisplayName(int32 Index)
{
	return (Index >= 0 && Index < TrainEquipmentSlotCount) ? GSlotNames[Index] : TEXT("");
}

int32 TrainEquipmentSlotIndexFromKey(const FString& Key)
{
	for (int32 i = 0; i < TrainEquipmentSlotCount; ++i)
	{
		if (Key.Equals(GSlotKeys[i], ESearchCase::IgnoreCase))
		{
			return i;
		}
	}
	return INDEX_NONE;
}

bool UTrainProfileSubsystem::IsItemStructValid(const FTrainProfileItem& Item)
{
	if (Item.InstanceId.IsEmpty() || Item.DefinitionId.IsEmpty() || !IsKnownItemKind(Item.Kind))
	{
		return false;
	}
	if (Item.IsKind(TEXT("Equipment")) && Item.GloryLevel < 0)
	{
		return false;
	}
	return true;
}

bool UTrainProfileSubsystem::IsInstanceIdInUse(const FTrainProfileData& InData, const FString& InId)
{
	if (InId.IsEmpty())
	{
		return false;
	}
	for (const FTrainProfileItem& Item : InData.Equipment)
	{
		if (Item.InstanceId == InId) { return true; }
	}
	for (const FTrainProfileItem& Item : InData.Bag)
	{
		if (Item.InstanceId == InId) { return true; }
	}
	for (const FTrainProfileMail& Mail : InData.Mailbox)
	{
		for (const FTrainProfileItem& Item : Mail.Attachments)
		{
			if (Item.InstanceId == InId) { return true; }
		}
	}
	return false;
}

FString UTrainProfileSubsystem::MakeInstanceId(const FTrainProfileData& InData, const TCHAR* Kind)
{
	const TCHAR* Prefix = IdPrefixForKind(Kind);
	for (int32 Attempt = 0; Attempt < 10000; ++Attempt)
	{
		const FString Id = FString::Printf(TEXT("%s-%08x"), Prefix, static_cast<uint32>(FMath::Rand()) & 0xffffffffu);
		if (!IsInstanceIdInUse(InData, Id))
		{
			return Id;
		}
	}
	return FString::Printf(TEXT("%s-%08x%08x"), Prefix, static_cast<uint32>(FMath::Rand()), static_cast<uint32>(FMath::Rand()));
}

FString UTrainProfileSubsystem::MakeMailId(const FTrainProfileData& InData)
{
	for (int32 Attempt = 0; Attempt < 10000; ++Attempt)
	{
		const FString Id = FString::Printf(TEXT("Mail-%08x"), static_cast<uint32>(FMath::Rand()) & 0xffffffffu);
		bool bUsed = false;
		for (const FTrainProfileMail& Mail : InData.Mailbox)
		{
			if (Mail.MailId == Id) { bUsed = true; break; }
		}
		if (!bUsed)
		{
			return Id;
		}
	}
	return FString::Printf(TEXT("Mail-%08x%08x"), static_cast<uint32>(FMath::Rand()), static_cast<uint32>(FMath::Rand()));
}

bool UTrainProfileSubsystem::IsValidProfileId(const FString& InId)
{
	if (InId.IsEmpty() || InId.Len() > 32)
	{
		return false;
	}
	for (const TCHAR Ch : InId)
	{
		const bool bAsciiAlnum = (Ch >= TEXT('A') && Ch <= TEXT('Z')) || (Ch >= TEXT('a') && Ch <= TEXT('z')) || (Ch >= TEXT('0') && Ch <= TEXT('9'));
		if (!bAsciiAlnum && Ch != TEXT('_') && Ch != TEXT('-'))
		{
			return false;
		}
	}
	return true;
}

FString UTrainProfileSubsystem::GetProfilesDirectory()
{
	return FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SaveGames"), TEXT("Profiles")));
}

FString UTrainProfileSubsystem::GetProfileFilePath(const FString& InId, const FString& Suffix)
{
	const FString Base = FPaths::Combine(GetProfilesDirectory(), InId + TEXT(".json"));
	return Suffix.IsEmpty() ? Base : Base + TEXT(".") + Suffix;
}

FString UTrainProfileSubsystem::QualityTierToString(ETrainQualityTier Tier)
{
	switch (Tier)
	{
	case ETrainQualityTier::Medium: return TEXT("Medium");
	case ETrainQualityTier::High: return TEXT("High");
	default: return TEXT("Low");
	}
}

bool UTrainProfileSubsystem::TryParseQualityTier(const FString& In, ETrainQualityTier& OutTier)
{
	if (In == TEXT("Low")) { OutTier = ETrainQualityTier::Low; return true; }
	if (In == TEXT("Medium")) { OutTier = ETrainQualityTier::Medium; return true; }
	if (In == TEXT("High")) { OutTier = ETrainQualityTier::High; return true; }
	return false;
}

FString UTrainProfileSubsystem::MakeCorruptPath(const FString& InId) const
{
	return GetProfileFilePath(InId, FString::Printf(TEXT("corrupt.%s"), *NowUtcStamp()));
}

FString UTrainProfileSubsystem::NowUtcStamp()
{
	return FDateTime::UtcNow().ToString(TEXT("%Y%m%d_%H%M%S"));
}

void UTrainProfileSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	ResolveStartupProfile();
}

bool UTrainProfileSubsystem::EnsureProfileForPIE(int32 PIEInstanceId, FString& OutError)
{
	OutError.Reset();
	if (PIEInstanceId < 0)
	{
		OutError = TEXT("无效的 PIE 槽位");
		return false;
	}
	const FString Id = FString::Printf(TEXT("PIE-%d"), PIEInstanceId);
	if (bHasProfile && Data.ProfileId == Id)
	{
		return true;
	}
	if (!SelectOrCreateProfile(Id, OutError))
	{
		return false;
	}
	StatusMessage = FString::Printf(TEXT("PIE 槽位 %d 自动分配档案 %s"), PIEInstanceId, *Id);
	return true;
}

void UTrainProfileSubsystem::ResolveStartupProfile(UWorld* World)
{
	if (bHasProfile)
	{
		return;
	}

	// PIE 下 GameInstance 子系统 Initialize 时 UE::GetPlayInEditorID() 可能尚不可用（实测返回 -1），
	// 因此世界就绪后再按 WorldContext 的 PIEInstance 解析一次。
	int32 PIEId = INDEX_NONE;
	if (World)
	{
		if (GEngine)
		{
			if (const FWorldContext* Ctx = GEngine->GetWorldContextFromWorld(World))
			{
				PIEId = Ctx->PIEInstance;
			}
		}
		if (PIEId < 0 && World->WorldType == EWorldType::PIE)
		{
			int32 ParsedId = INDEX_NONE;
			const FString PackageName = World->GetOutermost() ? World->GetOutermost()->GetName() : FString();
			UWorld::RemovePIEPrefix(PackageName, &ParsedId);
			if (ParsedId >= 0)
			{
				PIEId = ParsedId;
			}
		}
	}
	else
	{
		PIEId = UE::GetPlayInEditorID();
	}

	FString Err;
	if (PIEId >= 0)
	{
		if (!EnsureProfileForPIE(PIEId, Err))
		{
			StatusMessage = Err.IsEmpty() ? TEXT("无法打开档案") : Err;
			LastError = StatusMessage;
			UE_LOG(LogTemp, Warning, TEXT("[TrainProfile] PIE 槽位 %d 档案解析失败：%s"), PIEId, *StatusMessage);
		}
		else if (World)
		{
			UE_LOG(LogTemp, Display, TEXT("[TrainProfile] 世界就绪：PIEInstance=%d 档案=%s"), PIEId, *Data.ProfileId);
		}
		return;
	}

	FString Id;
	FString CmdId;
	if (FParse::Value(FCommandLine::Get(), TEXT("ProfileId="), CmdId))
	{
		if (!IsValidProfileId(CmdId))
		{
			StatusMessage = TEXT("档案名只能包含字母、数字、下划线和连字符（1–32 位）");
			LastError = StatusMessage;
			UE_LOG(LogTemp, Warning, TEXT("[TrainProfile] %s"), *StatusMessage);
			return;
		}
		Id = CmdId;
	}

	if (Id.IsEmpty())
	{
		StatusMessage = TEXT("请选择或新建档案");
		return;
	}

	if (!SelectOrCreateProfile(Id, Err))
	{
		StatusMessage = Err.IsEmpty() ? TEXT("无法打开档案") : Err;
		LastError = StatusMessage;
	}
	else
	{
		StatusMessage = PersistenceMessage;
	}
}

void UTrainProfileSubsystem::BuildDefaults(const FString& InId, FTrainProfileData& OutData)
{
	OutData = FTrainProfileData();
	OutData.SchemaVersion = CurrentSchemaVersion;
	OutData.ProfileId = InId;
	OutData.Hero.SelectedHeroId = TEXT("Hero01");
	OutData.Hero.RoleId = TEXT("Assault");
	OutData.Equipment.Init(FTrainProfileItem(), TrainEquipmentSlotCount);
	OutData.Weapon.WeaponId = TEXT("Weapon_Hero01");
	OutData.Weapon.Level = 1;
	OutData.Skills.Reset();
	for (const TCHAR* SkillId : { TEXT("BasicAttack"), TEXT("QSkill"), TEXT("Dodge") })
	{
		FTrainProfileSkillEntry E;
		E.SkillId = SkillId;
		E.Level = 1;
		OutData.Skills.Add(E);
	}
	OutData.Flow.FlowId = TEXT("Flow_Hero01");
	OutData.Flow.Level = 0;
	OutData.Flow.TalentChoice = TEXT("A");
	OutData.Runes.Reset();
	OutData.Runes.Add(TEXT("Rune_Attack"));
	OutData.Runes.Add(TEXT("Rune_Guard"));
	OutData.Runes.Add(TEXT("Rune_Insight"));
	OutData.Bag.Reset();
	OutData.DungeonKeys = 5;
	OutData.Glory.Current = 0;
	OutData.Glory.Highest = 0;
	OutData.Currencies.Gold = 0;
	OutData.Currencies.Essence = 0;
	OutData.Materials.Reset();
	OutData.Mailbox.Reset();
	OutData.ProcessedRewardIds.Reset();
	// S5 3.2: new profiles already contain the 3 initial runes (slots 1-3); mark the
	// one-time grant as processed so a reload does not try to grant them again.
	OutData.ProcessedRewardIds.Add(TEXT("InitRunes:S5"));
	OutData.Settings.QualityTier = ETrainQualityTier::Low;
	OutData.Settings.MouseSensitivity = 1.0f;
}

void UTrainProfileSubsystem::ResetToDefaults(const FString& InId)
{
	BuildDefaults(InId, Data);
	++Revision;
}

bool UTrainProfileSubsystem::SelectOrCreateProfile(const FString& InId, FString& OutError)
{
	OutError.Reset();
	if (!IsValidProfileId(InId))
	{
		OutError = TEXT("档案名只能包含字母、数字、下划线和连字符（1–32 位）");
		return false;
	}

	if (!LoadProfileFromDisk(InId, OutError))
	{
		return false;
	}

	++Revision;
	TrainQuality::Apply(Data.Settings.QualityTier, StatusMessage);
	return true;
}

void UTrainProfileSubsystem::ListExistingProfiles(TArray<FString>& OutIds) const
{
	OutIds.Reset();
	TArray<FString> Found;
	IFileManager::Get().FindFiles(Found, *(GetProfilesDirectory() / TEXT("*.json")), true, false);
	for (const FString& FileName : Found)
	{
		FString Id = FileName;
		Id.RemoveFromEnd(TEXT(".json"));
		if (!IsValidProfileId(Id))
		{
			continue;
		}
		FTrainProfileData Dummy;
		int32 Version = 0;
		TArray<FString> Warnings;
		FString Err;
		bool bTooNew = false;
		if (LoadValidatedProfileFile(GetProfileFilePath(Id), Id, Dummy, Version, Warnings, Err, bTooNew))
		{
			OutIds.AddUnique(Id);
		}
	}
	OutIds.Sort();
}

bool UTrainProfileSubsystem::SerializeProfile(const FTrainProfileData& InData, FString& OutJson) const
{
	TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetNumberField(TEXT("schemaVersion"), InData.SchemaVersion);
	Root->SetStringField(TEXT("profileId"), InData.ProfileId);

	{
		TSharedRef<FJsonObject> Hero = MakeShared<FJsonObject>();
		Hero->SetStringField(TEXT("selectedHeroId"), InData.Hero.SelectedHeroId);
		Hero->SetStringField(TEXT("roleId"), InData.Hero.RoleId);
		Root->SetObjectField(TEXT("hero"), Hero);
	}

	Root->SetArrayField(TEXT("equipment"), ItemsToJsonArray(InData.Equipment, true));

	{
		TSharedRef<FJsonObject> Weapon = MakeShared<FJsonObject>();
		Weapon->SetStringField(TEXT("weaponId"), InData.Weapon.WeaponId);
		Weapon->SetNumberField(TEXT("level"), InData.Weapon.Level);
		Root->SetObjectField(TEXT("weapon"), Weapon);
	}

	{
		TArray<TSharedPtr<FJsonValue>> SkillsJson;
		for (const FTrainProfileSkillEntry& E : InData.Skills)
		{
			TSharedRef<FJsonObject> S = MakeShared<FJsonObject>();
			S->SetStringField(TEXT("skillId"), E.SkillId);
			S->SetNumberField(TEXT("level"), E.Level);
			SkillsJson.Add(MakeShared<FJsonValueObject>(S));
		}
		Root->SetArrayField(TEXT("skills"), SkillsJson);
	}

	{
		TSharedRef<FJsonObject> Flow = MakeShared<FJsonObject>();
		Flow->SetStringField(TEXT("flowId"), InData.Flow.FlowId);
		Flow->SetNumberField(TEXT("level"), InData.Flow.Level);
		Flow->SetStringField(TEXT("talentChoice"), InData.Flow.TalentChoice.IsEmpty() ? FString(TEXT("A")) : InData.Flow.TalentChoice);
		Root->SetObjectField(TEXT("flow"), Flow);
	}

	Root->SetArrayField(TEXT("runes"), SlotArrayToJson(InData.Runes));
	Root->SetArrayField(TEXT("bag"), ItemsToJsonArray(InData.Bag, false));
	Root->SetNumberField(TEXT("dungeonKeys"), InData.DungeonKeys);

	{
		TSharedRef<FJsonObject> Glory = MakeShared<FJsonObject>();
		Glory->SetNumberField(TEXT("current"), InData.Glory.Current);
		Glory->SetNumberField(TEXT("highest"), InData.Glory.Highest);
		Root->SetObjectField(TEXT("glory"), Glory);
	}

	{
		TSharedRef<FJsonObject> Currencies = MakeShared<FJsonObject>();
		Currencies->SetNumberField(TEXT("gold"), InData.Currencies.Gold);
		Currencies->SetNumberField(TEXT("essence"), InData.Currencies.Essence);
		Root->SetObjectField(TEXT("currencies"), Currencies);
	}

	{
		TSharedRef<FJsonObject> Materials = MakeShared<FJsonObject>();
		TArray<FString> Keys;
		InData.Materials.GetKeys(Keys);
		Keys.Sort();
		for (const FString& K : Keys)
		{
			Materials->SetNumberField(K, InData.Materials[K]);
		}
		Root->SetObjectField(TEXT("materials"), Materials);
	}

	Root->SetArrayField(TEXT("mailbox"), MailboxToJsonArray(InData.Mailbox));
	Root->SetArrayField(TEXT("processedRewardIds"), StringArrayToJson(InData.ProcessedRewardIds));

	{
		TSharedRef<FJsonObject> Settings = MakeShared<FJsonObject>();
		Settings->SetStringField(TEXT("qualityTier"), QualityTierToString(InData.Settings.QualityTier));
		Settings->SetNumberField(TEXT("mouseSensitivity"), InData.Settings.MouseSensitivity);
		Root->SetObjectField(TEXT("settings"), Settings);
	}

	{
		TSharedRef<FJsonObject> Progress = MakeShared<FJsonObject>();
		Progress->SetNumberField(TEXT("level"), InData.WorldProgress.Level);
		Progress->SetNumberField(TEXT("dummyKills"), InData.WorldProgress.DummyKills);
		Progress->SetNumberField(TEXT("totalDamage"), InData.WorldProgress.TotalDamage);
		Root->SetObjectField(TEXT("worldProgress"), Progress);
	}

	{
		TSharedRef<FJsonObject> Party = MakeShared<FJsonObject>();
		Party->SetBoolField(TEXT("aiFillEnabled"), InData.Party.bAiFillEnabled);
		Party->SetStringField(TEXT("preferredRoleId"), InData.Party.PreferredRoleId);
		Root->SetObjectField(TEXT("party"), Party);
	}

	FString Result;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Result);
	if (!FJsonSerializer::Serialize(Root, Writer))
	{
		return false;
	}
	OutJson = Result;
	return true;
}

bool UTrainProfileSubsystem::LoadFileAsProfile(const FString& FilePath, const FString& ExpectedId, FTrainProfileData& OutData,
	int32& OutVersion, TArray<FString>& OutWarnings, FString& OutError, bool& bOutVersionTooNew) const
{
	FString Json;
	if (!FFileHelper::LoadFileToString(Json, *FilePath) || Json.IsEmpty())
	{
		OutError = TEXT("无法读取文件");
		return false;
	}
	return LoadAndValidateRaw(Json, ExpectedId, OutData, OutVersion, OutWarnings, OutError, bOutVersionTooNew);
}

bool UTrainProfileSubsystem::LoadValidatedProfileFile(const FString& FilePath, const FString& ExpectedId, FTrainProfileData& OutData,
	int32& OutVersion, TArray<FString>& OutWarnings, FString& OutError, bool& bOutVersionTooNew) const
{
	return LoadFileAsProfile(FilePath, ExpectedId, OutData, OutVersion, OutWarnings, OutError, bOutVersionTooNew);
}

bool UTrainProfileSubsystem::LoadAndValidateRaw(const FString& InJson, const FString& ExpectedId, FTrainProfileData& OutData,
	int32& OutVersion, TArray<FString>& OutWarnings, FString& OutError, bool& bOutVersionTooNew) const
{
	bOutVersionTooNew = false;
	OutVersion = 0;
	OutError.Reset();

	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(InJson);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		OutError = TEXT("JSON 解析失败");
		return false;
	}

	FString FileProfileId;
	if (!Root->TryGetStringField(TEXT("profileId"), FileProfileId) || FileProfileId.IsEmpty())
	{
		OutError = TEXT("缺少 profileId");
		return false;
	}
	if (FileProfileId != ExpectedId)
	{
		OutError = TEXT("profileId 与文件名不一致");
		return false;
	}

	int32 SchemaVersion = 0;
	if (Root->HasField(TEXT("schemaVersion")))
	{
		// v0 夹具不带 schemaVersion；带了就必须是合法非负数字。
		if (!Root->TryGetNumberField(TEXT("schemaVersion"), SchemaVersion) || SchemaVersion < 0)
		{
			OutError = TEXT("schemaVersion 缺失或非法");
			return false;
		}
	}

	if (SchemaVersion > CurrentSchemaVersion)
	{
		bOutVersionTooNew = true;
		OutError = FString::Printf(TEXT("存档版本过新，无法加载：%s"), *ExpectedId);
		return false;
	}

	OutVersion = SchemaVersion;

	auto Warn = [&OutWarnings](const FString& Msg)
	{
		OutWarnings.Add(FString::Printf(TEXT("[TrainProfile] 警告：%s"), *Msg));
	};

	FTrainProfileData Local;
	BuildDefaults(ExpectedId, Local);

	if (SchemaVersion == 0)
	{
		// v0 -> v1 migration: v0 only carries profileId, heroId, settings.qualityTier.
		FString HeroId;
		if (Root->TryGetStringField(TEXT("heroId"), HeroId) && !HeroId.IsEmpty())
		{
			Local.Hero.SelectedHeroId = HeroId;
		}
		const TSharedPtr<FJsonObject>* SettingsPtr = nullptr;
		if (Root->TryGetObjectField(TEXT("settings"), SettingsPtr) && SettingsPtr && SettingsPtr->IsValid())
		{
			FString TierStr;
			if ((*SettingsPtr)->TryGetStringField(TEXT("qualityTier"), TierStr))
			{
				ETrainQualityTier Tier;
				if (TryParseQualityTier(TierStr, Tier))
				{
					Local.Settings.QualityTier = Tier;
				}
			}
		}
		Warn(TEXT("检测到 v0 存档，已迁移到 v3 并补齐默认字段"));
		Local.SchemaVersion = CurrentSchemaVersion;
		FillDefaultsAndValidate(Local, 0, OutWarnings);
		OutData = Local;
		return true;
	}

	// ---- v1 fields ----
	const TSharedPtr<FJsonObject>* HeroPtr = nullptr;
	if (Root->TryGetObjectField(TEXT("hero"), HeroPtr) && HeroPtr && HeroPtr->IsValid())
	{
		FString V;
		if ((*HeroPtr)->TryGetStringField(TEXT("selectedHeroId"), V))
		{
			Local.Hero.SelectedHeroId = V;
		}
		else { Warn(TEXT("hero.selectedHeroId 缺失或类型非法，已用默认值")); }
		if ((*HeroPtr)->TryGetStringField(TEXT("roleId"), V))
		{
			Local.Hero.RoleId = V;
		}
		else { Warn(TEXT("hero.roleId 缺失或类型非法，已用默认值")); }
	}
	else
	{
		Warn(TEXT("hero 缺失或类型非法，已用默认值"));
	}

	const TArray<TSharedPtr<FJsonValue>>* EquipArr = nullptr;
	if (Root->TryGetArrayField(TEXT("equipment"), EquipArr) && EquipArr)
	{
		TArray<FTrainProfileItem> Slots;
		for (const TSharedPtr<FJsonValue>& V : *EquipArr)
		{
			FTrainProfileItem Item;
			if (!V.IsValid() || V->Type == EJson::Null)
			{
				Slots.Add(Item);
			}
			else if (SchemaVersion >= 3)
			{
				if (V->Type == EJson::Object)
				{
					FString Problem;
					if (ParseItemObject(V->AsObject(), Item, Problem))
					{
						if (Item.IsKind(TEXT("Equipment")))
						{
							Slots.Add(Item);
						}
						else
						{
							Warn(FString::Printf(TEXT("equipment 槽位物品 kind=%s 不是装备，已置空"), *Item.Kind));
							Slots.Add(FTrainProfileItem());
						}
					}
					else
					{
						Warn(FString::Printf(TEXT("equipment 存在非法槽位（%s），已置空"), *Problem));
						Slots.Add(FTrainProfileItem());
					}
				}
				else
				{
					Warn(TEXT("equipment 存在非法槽位，已置空"));
					Slots.Add(FTrainProfileItem());
				}
			}
			else
			{
				// v1/v2：装备槽恒为空；非空字符串置空并记警告。
				if (V->Type == EJson::String && !V->AsString().IsEmpty())
				{
					Warn(FString::Printf(TEXT("旧版 equipment 槽位 %s 非空，已置空"), *V->AsString()));
				}
				else if (V->Type != EJson::String)
				{
					Warn(TEXT("equipment 存在非法槽位，已置空"));
				}
				Slots.Add(FTrainProfileItem());
			}
		}
		if (Slots.Num() != TrainEquipmentSlotCount)
		{
			Warn(TEXT("equipment 槽位数量不是 5，已修正"));
		}
		Slots.SetNum(TrainEquipmentSlotCount);
		Local.Equipment = Slots;
	}
	else
	{
		Warn(TEXT("equipment 缺失或类型非法，已用默认值"));
	}

	const TSharedPtr<FJsonObject>* WeaponPtr = nullptr;
	if (Root->TryGetObjectField(TEXT("weapon"), WeaponPtr) && WeaponPtr && WeaponPtr->IsValid())
	{
		FString V;
		if ((*WeaponPtr)->TryGetStringField(TEXT("weaponId"), V)) { Local.Weapon.WeaponId = V; }
		int32 Lv = 1;
		if ((*WeaponPtr)->TryGetNumberField(TEXT("level"), Lv)) { Local.Weapon.Level = Lv; }
		else { Warn(TEXT("weapon.level 缺失或类型非法，已用默认值")); }
	}
	else
	{
		Warn(TEXT("weapon 缺失或类型非法，已用默认值"));
	}

	const TArray<TSharedPtr<FJsonValue>>* SkillsArr = nullptr;
	if (Root->TryGetArrayField(TEXT("skills"), SkillsArr) && SkillsArr)
	{
		TArray<FTrainProfileSkillEntry> Skills;
		for (const TSharedPtr<FJsonValue>& V : *SkillsArr)
		{
			if (!V.IsValid() || V->Type != EJson::Object)
			{
				Warn(TEXT("skills 存在非法条目，已跳过"));
				continue;
			}
			const TSharedPtr<FJsonObject> Obj = V->AsObject();
			FTrainProfileSkillEntry E;
			if (!Obj.IsValid() || !Obj->TryGetStringField(TEXT("skillId"), E.SkillId) || E.SkillId.IsEmpty())
			{
				Warn(TEXT("skills 条目缺少 skillId，已跳过"));
				continue;
			}
			int32 Lv = 1;
			if (!Obj->TryGetNumberField(TEXT("level"), Lv))
			{
				Warn(FString::Printf(TEXT("skills 条目 %s 的 level 非法，已用 1"), *E.SkillId));
			}
			E.Level = Lv;
			Skills.Add(E);
		}
		Local.Skills = Skills;
	}
	else
	{
		Warn(TEXT("skills 缺失或类型非法，已用默认值"));
	}

	const TSharedPtr<FJsonObject>* FlowPtr = nullptr;
	if (Root->TryGetObjectField(TEXT("flow"), FlowPtr) && FlowPtr && FlowPtr->IsValid())
	{
		FString V;
		if ((*FlowPtr)->TryGetStringField(TEXT("flowId"), V)) { Local.Flow.FlowId = V; }
		int32 Lv = 0;
		if ((*FlowPtr)->TryGetNumberField(TEXT("level"), Lv)) { Local.Flow.Level = Lv; }
		else { Warn(TEXT("flow.level 缺失或类型非法，已用默认值")); }
		FString ChoiceStr;
		if ((*FlowPtr)->TryGetStringField(TEXT("talentChoice"), ChoiceStr) && !ChoiceStr.IsEmpty())
		{
			Local.Flow.TalentChoice = ChoiceStr;
		}
		else if (SchemaVersion >= 3)
		{
			Warn(TEXT("flow.talentChoice 缺失或类型非法，已用默认值 A"));
		}
	}
	else
	{
		Warn(TEXT("flow 缺失或类型非法，已用默认值"));
	}

	const TArray<TSharedPtr<FJsonValue>>* RunesArr = nullptr;
	if (Root->TryGetArrayField(TEXT("runes"), RunesArr) && RunesArr)
	{
		TArray<FString> Slots;
		for (const TSharedPtr<FJsonValue>& V : *RunesArr)
		{
			if (V.IsValid() && V->Type == EJson::Null)
			{
				Slots.Add(FString());
			}
			else if (V.IsValid() && V->Type == EJson::String)
			{
				Slots.Add(V->AsString());
			}
			else
			{
				Warn(TEXT("runes 存在非法槽位，已置空"));
				Slots.Add(FString());
			}
		}
		if (Slots.Num() != 3)
		{
			Warn(TEXT("runes 槽位数量不是 3，已修正"));
		}
		Slots.SetNum(3);
		Local.Runes = Slots;
	}
	else
	{
		Warn(TEXT("runes 缺失或类型非法，已用默认值"));
	}

	auto ParseStringArray = [&Root, &Warn](const TCHAR* Field, TArray<FString>& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (Root->TryGetArrayField(Field, Arr) && Arr)
		{
			Out.Reset();
			for (const TSharedPtr<FJsonValue>& V : *Arr)
			{
				if (V.IsValid() && V->Type == EJson::String)
				{
					Out.Add(V->AsString());
				}
				else
				{
					Warn(FString::Printf(TEXT("%s 存在非字符串条目，已跳过"), Field));
				}
			}
		}
		else
		{
			Warn(FString::Printf(TEXT("%s 缺失或类型非法，已用默认值"), Field));
		}
	};
	TSet<FString> UsedItemIds;
	auto ParseLegacyGlory = [](const FString& S, bool& bOutParsed) -> int32
	{
		bOutParsed = false;
		if (!S.StartsWith(TEXT("ChestEquip:")))
		{
			return 0;
		}
		const FString NumStr = S.Mid(11);
		if (NumStr.IsEmpty())
		{
			return 0;
		}
		for (const TCHAR Ch : NumStr)
		{
			if (Ch < TEXT('0') || Ch > TEXT('9'))
			{
				return 0;
			}
		}
		bOutParsed = true;
		return FCString::Atoi(*NumStr);
	};
	auto MakeLegacyEquip = [&UsedItemIds](int32 GloryVal) -> FTrainProfileItem
	{
		FTrainProfileItem Item;
		Item.Kind = TEXT("Equipment");
		Item.InstanceId = MakeUniqueId(TEXT("Eq"), UsedItemIds);
		UsedItemIds.Add(Item.InstanceId);
		Item.DefinitionId = TEXT("LegacyEquip");
		Item.GloryLevel = GloryVal;
		Item.AffixLevel = 0;
		Item.AffixValue = 0.f;
		Item.Gem.Reset();
		return Item;
	};
	TSet<FString> UsedMailIds;

	if (SchemaVersion >= 3)
	{
		const TArray<TSharedPtr<FJsonValue>>* BagArr = nullptr;
		if (Root->TryGetArrayField(TEXT("bag"), BagArr) && BagArr)
		{
			Local.Bag.Reset();
			for (const TSharedPtr<FJsonValue>& V : *BagArr)
			{
				FTrainProfileItem Item;
				FString Problem;
				if (V.IsValid() && V->Type == EJson::Object && ParseItemObject(V->AsObject(), Item, Problem))
				{
					Local.Bag.Add(Item);
				}
				else
				{
					Warn(FString::Printf(TEXT("bag 存在非法条目，已跳过（%s）"), *Problem));
				}
			}
		}
		else
		{
			Warn(TEXT("bag 缺失或类型非法，已用默认值"));
		}

		const TArray<TSharedPtr<FJsonValue>>* MailArr = nullptr;
		if (Root->TryGetArrayField(TEXT("mailbox"), MailArr) && MailArr)
		{
			Local.Mailbox.Reset();
			for (const TSharedPtr<FJsonValue>& V : *MailArr)
			{
				if (!V.IsValid() || V->Type != EJson::Object)
				{
					Warn(TEXT("mailbox 存在非法邮件，已跳过"));
					continue;
				}
				const TSharedPtr<FJsonObject> Obj = V->AsObject();
				FTrainProfileMail Mail;
				if (!Obj.IsValid() || !Obj->TryGetStringField(TEXT("mailId"), Mail.MailId) || Mail.MailId.IsEmpty())
				{
					Mail.MailId = MakeUniqueId(TEXT("Mail"), UsedMailIds);
					Warn(TEXT("mailbox 邮件缺少 mailId，已重新生成"));
				}
				else if (UsedMailIds.Contains(Mail.MailId))
				{
					Mail.MailId = MakeUniqueId(TEXT("Mail"), UsedMailIds);
					Warn(TEXT("mailbox 邮件 mailId 重复，已重新生成"));
				}
				UsedMailIds.Add(Mail.MailId);
				Obj->TryGetStringField(TEXT("subject"), Mail.Subject);
				Obj->TryGetStringField(TEXT("body"), Mail.Body);
				double NumV = 0.0;
				if (Obj->TryGetNumberField(TEXT("createdAt"), NumV)) { Mail.CreatedAt = static_cast<int64>(NumV); }
				if (Obj->TryGetNumberField(TEXT("expiresAt"), NumV)) { Mail.ExpiresAt = static_cast<int64>(NumV); }
				const TArray<TSharedPtr<FJsonValue>>* AttArr = nullptr;
				if (Obj->TryGetArrayField(TEXT("attachments"), AttArr) && AttArr)
				{
					for (const TSharedPtr<FJsonValue>& AV : *AttArr)
					{
						FTrainProfileItem Item;
						FString Problem;
						if (AV.IsValid() && AV->Type == EJson::Object && ParseItemObject(AV->AsObject(), Item, Problem))
						{
							Mail.Attachments.Add(Item);
						}
						else
						{
							Warn(FString::Printf(TEXT("mailbox 附件非法，已跳过（%s）"), *Problem));
						}
					}
				}
				Local.Mailbox.Add(Mail);
			}
		}
		else
		{
			Warn(TEXT("mailbox 缺失或类型非法，已用默认值"));
		}
	}
	else
	{
		const TArray<TSharedPtr<FJsonValue>>* BagArr = nullptr;
		if (Root->TryGetArrayField(TEXT("bag"), BagArr) && BagArr)
		{
			Local.Bag.Reset();
			for (const TSharedPtr<FJsonValue>& V : *BagArr)
			{
				if (!V.IsValid() || V->Type != EJson::String)
				{
					Warn(TEXT("bag 存在非字符串条目，已跳过"));
					continue;
				}
				const FString S = V->AsString();
				bool bParsed = false;
				int32 N = ParseLegacyGlory(S, bParsed);
				if (!bParsed)
				{
					Warn(FString::Printf(TEXT("bag 旧条目无法解析（%s），已转为 LegacyEquip gloryLevel=0"), *S));
					N = 0;
				}
				Local.Bag.Add(MakeLegacyEquip(N));
			}
		}
		else
		{
			Warn(TEXT("bag 缺失或类型非法，已用默认值"));
		}

		const TArray<TSharedPtr<FJsonValue>>* MailArr = nullptr;
		if (Root->TryGetArrayField(TEXT("mailbox"), MailArr) && MailArr)
		{
			Local.Mailbox.Reset();
			for (const TSharedPtr<FJsonValue>& V : *MailArr)
			{
				if (!V.IsValid() || V->Type != EJson::String)
				{
					Warn(TEXT("mailbox 存在非字符串条目，已跳过"));
					continue;
				}
				const FString S = V->AsString();
				bool bParsed = false;
				int32 N = ParseLegacyGlory(S, bParsed);
				if (!bParsed)
				{
					Warn(FString::Printf(TEXT("mailbox 旧条目无法解析（%s），已转为 LegacyEquip gloryLevel=0"), *S));
					N = 0;
				}
				FTrainProfileMail Mail;
				Mail.MailId = MakeUniqueId(TEXT("Mail"), UsedMailIds);
				UsedMailIds.Add(Mail.MailId);
				Mail.Subject = TEXT("旧版宝箱奖励（溢出）");
				Mail.Body = TEXT("S4 旧版溢出装备，已自动转换为旧版宝箱装备。");
				Mail.Attachments.Add(MakeLegacyEquip(N));
				Mail.CreatedAt = 0;
				Mail.ExpiresAt = 0;
				Local.Mailbox.Add(Mail);
			}
		}
		else
		{
			Warn(TEXT("mailbox 缺失或类型非法，已用默认值"));
		}
	}
	ParseStringArray(TEXT("processedRewardIds"), Local.ProcessedRewardIds);

	int32 IntV = 0;
	if (Root->TryGetNumberField(TEXT("dungeonKeys"), IntV)) { Local.DungeonKeys = IntV; }
	else { Warn(TEXT("dungeonKeys 缺失或类型非法，已用默认值")); }

	const TSharedPtr<FJsonObject>* GloryPtr = nullptr;
	if (Root->TryGetObjectField(TEXT("glory"), GloryPtr) && GloryPtr && GloryPtr->IsValid())
	{
		if ((*GloryPtr)->TryGetNumberField(TEXT("current"), IntV)) { Local.Glory.Current = IntV; }
		if ((*GloryPtr)->TryGetNumberField(TEXT("highest"), IntV)) { Local.Glory.Highest = IntV; }
	}
	else
	{
		Warn(TEXT("glory 缺失或类型非法，已用默认值"));
	}

	const TSharedPtr<FJsonObject>* CurrPtr = nullptr;
	if (Root->TryGetObjectField(TEXT("currencies"), CurrPtr) && CurrPtr && CurrPtr->IsValid())
	{
		if ((*CurrPtr)->TryGetNumberField(TEXT("gold"), IntV)) { Local.Currencies.Gold = IntV; }
		if ((*CurrPtr)->TryGetNumberField(TEXT("essence"), IntV)) { Local.Currencies.Essence = IntV; }
	}
	else
	{
		Warn(TEXT("currencies 缺失或类型非法，已用默认值"));
	}

	const TSharedPtr<FJsonObject>* MatPtr = nullptr;
	if (Root->TryGetObjectField(TEXT("materials"), MatPtr) && MatPtr && MatPtr->IsValid())
	{
		Local.Materials.Reset();
		for (const auto& Pair : (*MatPtr)->Values)
		{
			const FString MatKey(Pair.Key);
			if (Pair.Value.IsValid() && Pair.Value->Type == EJson::Number)
			{
				Local.Materials.Add(MatKey, static_cast<int32>(Pair.Value->AsNumber()));
			}
			else
			{
				Warn(FString::Printf(TEXT("materials.%s 类型非法，已跳过"), *MatKey));
			}
		}
	}
	else
	{
		Warn(TEXT("materials 缺失或类型非法，已用默认值"));
	}

	const TSharedPtr<FJsonObject>* SettingsPtr = nullptr;
	if (Root->TryGetObjectField(TEXT("settings"), SettingsPtr) && SettingsPtr && SettingsPtr->IsValid())
	{
		FString TierStr;
		if ((*SettingsPtr)->TryGetStringField(TEXT("qualityTier"), TierStr))
		{
			ETrainQualityTier Tier;
			if (TryParseQualityTier(TierStr, Tier))
			{
				Local.Settings.QualityTier = Tier;
			}
			else
			{
				Warn(TEXT("settings.qualityTier 非法，已用默认值 Low"));
			}
		}
		else { Warn(TEXT("settings.qualityTier 缺失或类型非法，已用默认值 Low")); }
		double Sens = 1.0;
		if ((*SettingsPtr)->TryGetNumberField(TEXT("mouseSensitivity"), Sens))
		{
			Local.Settings.MouseSensitivity = static_cast<float>(Sens);
		}
		else { Warn(TEXT("settings.mouseSensitivity 缺失或类型非法，已用默认值 1.0")); }
	}
	else
	{
		Warn(TEXT("settings 缺失或类型非法，已用默认值"));
	}

	// ---- v2 fields ----
	if (SchemaVersion < 2)
	{
		Warn(TEXT("检测到 v1 存档，已迁移到 v2 并补齐 worldProgress/party 默认字段"));
	}
	else
	{
		const TSharedPtr<FJsonObject>* ProgressPtr = nullptr;
		if (Root->TryGetObjectField(TEXT("worldProgress"), ProgressPtr) && ProgressPtr && ProgressPtr->IsValid())
		{
			double NumV = 0.0;
			if ((*ProgressPtr)->TryGetNumberField(TEXT("level"), NumV)) { Local.WorldProgress.Level = static_cast<int32>(NumV); }
			else { Warn(TEXT("worldProgress.level 缺失或类型非法，已用默认值 1")); }
			if ((*ProgressPtr)->TryGetNumberField(TEXT("dummyKills"), NumV)) { Local.WorldProgress.DummyKills = static_cast<int32>(NumV); }
			else { Warn(TEXT("worldProgress.dummyKills 缺失或类型非法，已用默认值 0")); }
			if ((*ProgressPtr)->TryGetNumberField(TEXT("totalDamage"), NumV)) { Local.WorldProgress.TotalDamage = static_cast<int32>(NumV); }
			else { Warn(TEXT("worldProgress.totalDamage 缺失或类型非法，已用默认值 0")); }
		}
		else
		{
			Warn(TEXT("worldProgress 缺失或类型非法，已用默认值"));
		}

		const TSharedPtr<FJsonObject>* PartyPtr = nullptr;
		if (Root->TryGetObjectField(TEXT("party"), PartyPtr) && PartyPtr && PartyPtr->IsValid())
		{
			bool bFill = false;
			if ((*PartyPtr)->TryGetBoolField(TEXT("aiFillEnabled"), bFill)) { Local.Party.bAiFillEnabled = bFill; }
			else { Warn(TEXT("party.aiFillEnabled 缺失或类型非法，已用默认值 false")); }
			FString RoleStr;
			if ((*PartyPtr)->TryGetStringField(TEXT("preferredRoleId"), RoleStr)) { Local.Party.PreferredRoleId = RoleStr; }
			else { Warn(TEXT("party.preferredRoleId 缺失或类型非法，已用默认值 Assault")); }
		}
		else
		{
			Warn(TEXT("party 缺失或类型非法，已用默认值"));
		}
	}

	FillDefaultsAndValidate(Local, SchemaVersion, OutWarnings);
	OutData = Local;
	return true;
}

void UTrainProfileSubsystem::FillDefaultsAndValidate(FTrainProfileData& InOut, int32 Version, TArray<FString>& Warnings) const
{
	auto Warn = [&Warnings](const FString& Msg)
	{
		Warnings.Add(FString::Printf(TEXT("[TrainProfile] 警告：%s"), *Msg));
	};

	InOut.SchemaVersion = CurrentSchemaVersion;

	const UTrainGameData* GameData = nullptr;
	if (UGameInstance* GI = GetGameInstance())
	{
		GameData = GI->GetSubsystem<UTrainGameData>();
		if (GameData)
		{
			const_cast<UTrainGameData*>(GameData)->EnsureLoaded();
		}
	}

	if (InOut.Hero.SelectedHeroId.IsEmpty())
	{
		InOut.Hero.SelectedHeroId = TEXT("Hero01");
		Warn(TEXT("hero.selectedHeroId 为空，已用默认值 Hero01"));
	}
	else if (GameData && GameData->IsDataValid() && GameData->FindTable(TEXT("Heroes")))
	{
		if (!GameData->FindHero(FName(*InOut.Hero.SelectedHeroId)))
		{
			Warn(FString::Printf(TEXT("hero.selectedHeroId %s 不存在于 Heroes 表，已用默认值 Hero01"), *InOut.Hero.SelectedHeroId));
			InOut.Hero.SelectedHeroId = TEXT("Hero01");
		}
	}

	if (InOut.Hero.RoleId.IsEmpty())
	{
		InOut.Hero.RoleId = TEXT("Assault");
		Warn(TEXT("hero.roleId 为空，已用默认值 Assault"));
	}
	else if (GameData && GameData->IsDataValid() && GameData->FindTable(TEXT("Roles")))
	{
		if (!GameData->FindRole(FName(*InOut.Hero.RoleId)))
		{
			Warn(FString::Printf(TEXT("hero.roleId %s 不存在于 Roles 表，已用默认值 Assault"), *InOut.Hero.RoleId));
			InOut.Hero.RoleId = TEXT("Assault");
		}
	}

	// ---- S5 v3: items / weapon / flow / skills / bag / runes / mailbox / glory ----
	const bool bDataOk = GameData && GameData->IsDataValid();
	auto GetRuleInt = [GameData, bDataOk](const TCHAR* RuleId, int32 DefaultValue) -> int32
	{
		if (bDataOk)
		{
			if (const FTrainGameRuleRow* Row = GameData->FindGameRule(FName(RuleId)))
			{
				return FMath::RoundToInt(Row->Value);
			}
		}
		return DefaultValue;
	};
	const int32 MailboxCapacity = FMath::Max(1, GetRuleInt(TEXT("MailboxCapacity"), 50));

	auto ComputeAffixValue = [](const FTrainEquipmentRow& Row, int32 Level) -> float
	{
		float V = Row.AffixValueMin;
		if (Row.AffixLevelMax > Row.AffixLevelMin)
		{
			const float Ratio = static_cast<float>(Level - Row.AffixLevelMin) / static_cast<float>(Row.AffixLevelMax - Row.AffixLevelMin);
			V = Row.AffixValueMin + (Row.AffixValueMax - Row.AffixValueMin) * Ratio;
		}
		return FMath::RoundToFloat(V * 10000.f) / 10000.f;
	};

	TSet<FString> UsedInstanceIds;
	auto ValidateItem = [&](FTrainProfileItem& Item, const TCHAR* Where) -> bool
	{
		if (Item.IsEmpty())
		{
			return false;
		}
		if (!IsKnownItemKind(Item.Kind))
		{
			Warn(FString::Printf(TEXT("%s 物品 kind 非法（%s），已丢弃"), Where, *Item.Kind));
			Item = FTrainProfileItem();
			return false;
		}
		Item.Kind = NormalizeKind(Item.Kind);
		if (Item.DefinitionId.IsEmpty())
		{
			Warn(FString::Printf(TEXT("%s 物品缺少 definitionId，已丢弃"), Where));
			Item = FTrainProfileItem();
			return false;
		}
		if (Item.IsKind(TEXT("Equipment")))
		{
			if (Item.DefinitionId.Equals(TEXT("LegacyEquip"), ESearchCase::IgnoreCase))
			{
				Item.DefinitionId = TEXT("LegacyEquip");
				if (Item.GloryLevel < 0)
				{
					Item.GloryLevel = 0;
					Warn(FString::Printf(TEXT("%s 旧版装备 gloryLevel 小于 0，已修正为 0"), Where));
				}
				Item.AffixLevel = 0;
				Item.AffixValue = 0.f;
				Item.Gem.Reset();
			}
			else
			{
				const FTrainEquipmentRow* Row = bDataOk ? GameData->FindEquipment(FName(*Item.DefinitionId)) : nullptr;
				if (bDataOk && !Row)
				{
					Warn(FString::Printf(TEXT("%s 装备定义 %s 不存在，已丢弃"), Where, *Item.DefinitionId));
					Item = FTrainProfileItem();
					return false;
				}
				if (Item.GloryLevel < 1)
				{
					Item.GloryLevel = 1;
					Warn(FString::Printf(TEXT("%s 装备 %s 的 gloryLevel 非法，已修正为 1"), Where, *Item.DefinitionId));
				}
				if (Row)
				{
					const int32 MinLv = FMath::Max(1, Row->AffixLevelMin);
					const int32 MaxLv = FMath::Max(MinLv, Row->AffixLevelMax);
					if (Item.AffixLevel < MinLv || Item.AffixLevel > MaxLv)
					{
						Warn(FString::Printf(TEXT("%s 装备 %s 的 affixLevel %d 越界，已裁剪到 [%d, %d]"), Where, *Item.DefinitionId, Item.AffixLevel, MinLv, MaxLv));
						Item.AffixLevel = FMath::Clamp(Item.AffixLevel, MinLv, MaxLv);
					}
					if (!FMath::IsFinite(Item.AffixValue) || Item.AffixValue < 0.f || (Item.AffixValue == 0.f && Row->AffixValueMin > 0.f))
					{
						Warn(FString::Printf(TEXT("%s 装备 %s 的 affixValue 非法，已按词条等级重算"), Where, *Item.DefinitionId));
						Item.AffixValue = ComputeAffixValue(*Row, Item.AffixLevel);
					}
					if (!Item.Gem.IsEmpty())
					{
						const bool bHasSocket = Row->GemSockets.Equals(TEXT("1"));
						const bool bGemExists = !bDataOk || GameData->FindGem(FName(*Item.Gem)) != nullptr;
						if (!bHasSocket || !bGemExists)
						{
							Warn(FString::Printf(TEXT("%s 装备 %s 的镶嵌宝石 %s 非法，已清空"), Where, *Item.DefinitionId, *Item.Gem));
							Item.Gem.Reset();
						}
					}
				}
			}
		}
		else if (Item.IsKind(TEXT("Gem")))
		{
			if (bDataOk && !GameData->FindGem(FName(*Item.DefinitionId)))
			{
				Warn(FString::Printf(TEXT("%s 宝石定义 %s 不存在，已丢弃"), Where, *Item.DefinitionId));
				Item = FTrainProfileItem();
				return false;
			}
			Item.GloryLevel = 0;
			Item.AffixLevel = 0;
			Item.AffixValue = 0.f;
			Item.Gem.Reset();
		}
		else
		{
			if (bDataOk && !GameData->FindRune(FName(*Item.DefinitionId)))
			{
				Warn(FString::Printf(TEXT("%s 铭文定义 %s 不存在，已丢弃"), Where, *Item.DefinitionId));
				Item = FTrainProfileItem();
				return false;
			}
			Item.GloryLevel = 0;
			Item.AffixLevel = 0;
			Item.AffixValue = 0.f;
			Item.Gem.Reset();
		}
		const TCHAR* ExpectedPrefix = IdPrefixForKind(*Item.Kind);
		const bool bIdOk = !Item.InstanceId.IsEmpty()
			&& !UsedInstanceIds.Contains(Item.InstanceId)
			&& Item.InstanceId.StartsWith(FString(ExpectedPrefix) + TEXT("-"));
		if (!bIdOk)
		{
			if (!Item.InstanceId.IsEmpty())
			{
				Warn(FString::Printf(TEXT("%s 物品 instanceId %s 非法或重复，已重新生成"), Where, *Item.InstanceId));
			}
			Item.InstanceId = MakeUniqueId(ExpectedPrefix, UsedInstanceIds);
		}
		UsedInstanceIds.Add(Item.InstanceId);
		return true;
	};

	// ---- S5 v3: equipment (5 slots) ----
	{
		TArray<FTrainProfileItem> Slots;
		Slots.SetNum(TrainEquipmentSlotCount);
		for (int32 i = 0; i < TrainEquipmentSlotCount; ++i)
		{
			FTrainProfileItem Item = InOut.Equipment.IsValidIndex(i) ? InOut.Equipment[i] : FTrainProfileItem();
			if (!ValidateItem(Item, TEXT("equipment")))
			{
				continue;
			}
			if (!Item.IsKind(TEXT("Equipment")))
			{
				Warn(FString::Printf(TEXT("equipment 槽位 %d 物品 kind=%s 不是装备，已置空"), i, *Item.Kind));
				continue;
			}
			if (bDataOk && !Item.DefinitionId.Equals(TEXT("LegacyEquip")))
			{
				if (const FTrainEquipmentRow* Row = GameData->FindEquipment(FName(*Item.DefinitionId)))
				{
					const int32 SlotIdx = TrainEquipmentSlotIndexFromKey(Row->Slot);
					if (SlotIdx != i)
					{
						Warn(FString::Printf(TEXT("equipment 槽位 %d 的装备 %s 部位为 %s，不匹配，已置空"), i, *Item.DefinitionId, *Row->Slot));
						continue;
					}
				}
			}
			Slots[i] = Item;
		}
		InOut.Equipment = MoveTemp(Slots);
	}

	// ---- S5 v3: weapon ----
	FString DefaultWeaponId = TEXT("Weapon_Hero01");
	FString DefaultFlowId = TEXT("Flow_Hero01");
	if (bDataOk)
	{
		if (const FTrainHeroRow* HeroRow = GameData->FindHero(FName(*InOut.Hero.SelectedHeroId)))
		{
			if (!HeroRow->StartingWeaponId.IsEmpty()) { DefaultWeaponId = HeroRow->StartingWeaponId; }
			if (!HeroRow->FlowId.IsEmpty()) { DefaultFlowId = HeroRow->FlowId; }
		}
	}
	if (InOut.Weapon.WeaponId.IsEmpty())
	{
		InOut.Weapon.WeaponId = DefaultWeaponId;
		Warn(FString::Printf(TEXT("weapon.weaponId 为空，已用默认值 %s"), *DefaultWeaponId));
	}
	else if (bDataOk)
	{
		if (const FTrainWeaponRow* WRow = GameData->FindWeapon(FName(*InOut.Weapon.WeaponId)))
		{
			const int32 MaxLv = FMath::Max(1, WRow->MaxLevel);
			if (InOut.Weapon.Level < 1 || InOut.Weapon.Level > MaxLv)
			{
				Warn(FString::Printf(TEXT("weapon.level %d 越界，已裁剪到 [1, %d]"), InOut.Weapon.Level, MaxLv));
				InOut.Weapon.Level = FMath::Clamp(InOut.Weapon.Level, 1, MaxLv);
			}
		}
		else
		{
			const FString OldId = InOut.Weapon.WeaponId;
			InOut.Weapon.WeaponId = DefaultWeaponId;
			Warn(FString::Printf(TEXT("weapon.weaponId %s 不存在于 Weapons 表，已用默认值 %s"), *OldId, *DefaultWeaponId));
		}
	}
	if (InOut.Weapon.Level < 1)
	{
		InOut.Weapon.Level = 1;
		Warn(TEXT("weapon.level 小于 1，已用默认值 1"));
	}

	// Skills: drop invalid/unknown entries (when data available), dedupe, ensure the three defaults, sort.
	{
		TArray<FTrainProfileSkillEntry> Cleaned;
		TSet<FString> Seen;
		for (const FTrainProfileSkillEntry& E : InOut.Skills)
		{
			if (E.SkillId.IsEmpty() || Seen.Contains(E.SkillId))
			{
				Warn(TEXT("skills 存在空或重复条目，已清理"));
				continue;
			}
			if (GameData && GameData->IsDataValid() && GameData->FindTable(TEXT("Skills")) && !GameData->FindSkill(FName(*E.SkillId)))
			{
				Warn(FString::Printf(TEXT("skills 条目 %s 不存在于 Skills 表，已移除"), *E.SkillId));
				continue;
			}
			FTrainProfileSkillEntry Copy = E;
			if (Copy.Level < 1)
			{
				Copy.Level = 1;
				Warn(FString::Printf(TEXT("skills 条目 %s 的 level 小于 1，已用默认值 1"), *Copy.SkillId));
			}
			if (bDataOk)
			{
				if (const FTrainSkillRow* SkillRow = GameData->FindSkill(FName(*Copy.SkillId)))
				{
					const int32 MaxLv = FMath::Max(1, SkillRow->MaxLevel);
					if (Copy.Level > MaxLv)
					{
						Warn(FString::Printf(TEXT("skills 条目 %s 的 level %d 超过上限 %d，已裁剪"), *Copy.SkillId, Copy.Level, MaxLv));
						Copy.Level = MaxLv;
					}
				}
			}
			Seen.Add(Copy.SkillId);
			Cleaned.Add(Copy);
		}
		for (const TCHAR* Required : { TEXT("BasicAttack"), TEXT("QSkill"), TEXT("Dodge") })
		{
			if (!Seen.Contains(Required))
			{
				FTrainProfileSkillEntry E;
				E.SkillId = Required;
				E.Level = 1;
				Cleaned.Add(E);
				Warn(FString::Printf(TEXT("skills 缺少必需条目 %s，已补齐为 1 级"), Required));
			}
		}
		Cleaned.Sort([](const FTrainProfileSkillEntry& A, const FTrainProfileSkillEntry& B)
		{
			return A.SkillId < B.SkillId;
		});
		InOut.Skills = Cleaned;
	}

	// ---- S5 v3: flow ----
	if (InOut.Flow.FlowId.IsEmpty())
	{
		InOut.Flow.FlowId = DefaultFlowId;
		Warn(FString::Printf(TEXT("flow.flowId 为空，已用默认值 %s"), *DefaultFlowId));
	}
	else if (bDataOk && GameData->GetMaxFlowLevel(FName(*InOut.Flow.FlowId)) <= 0)
	{
		const FString OldFlowId = InOut.Flow.FlowId;
		InOut.Flow.FlowId = DefaultFlowId;
		Warn(FString::Printf(TEXT("flow.flowId %s 不存在于 Flows 表，已用默认值 %s"), *OldFlowId, *DefaultFlowId));
	}
	{
		const int32 MaxFlow = bDataOk ? GameData->GetMaxFlowLevel(FName(*InOut.Flow.FlowId)) : 0;
		if (InOut.Flow.Level < 0 || (MaxFlow > 0 && InOut.Flow.Level > MaxFlow))
		{
			const int32 NewLevel = FMath::Clamp(InOut.Flow.Level, 0, FMath::Max(0, MaxFlow));
			Warn(FString::Printf(TEXT("flow.level %d 越界，已裁剪为 %d"), InOut.Flow.Level, NewLevel));
			InOut.Flow.Level = NewLevel;
		}
	}
	if (!InOut.Flow.TalentChoice.Equals(TEXT("A")) && !InOut.Flow.TalentChoice.Equals(TEXT("B")))
	{
		Warn(FString::Printf(TEXT("flow.talentChoice %s 非法，已用默认值 A"), *InOut.Flow.TalentChoice));
		InOut.Flow.TalentChoice = TEXT("A");
	}

	// ---- S5 v3: bag ----
	{
		TArray<FTrainProfileItem> Cleaned;
		for (FTrainProfileItem& Item : InOut.Bag)
		{
			if (ValidateItem(Item, TEXT("bag")))
			{
				Cleaned.Add(Item);
			}
		}
		if (Cleaned.Num() != InOut.Bag.Num())
		{
			Warn(FString::Printf(TEXT("bag 无效物品已清理 %d→%d 条"), InOut.Bag.Num(), Cleaned.Num()));
		}
		InOut.Bag = MoveTemp(Cleaned);
		if (InOut.Bag.Num() > MaxBagEntries)
		{
			InOut.Bag.SetNum(MaxBagEntries);
			Warn(TEXT("bag 超过 1000 条，已截断到 1000 条"));
		}
	}

	// ---- S5 v3: mailbox ----
	{
		const int64 NowUnix = FDateTime::UtcNow().ToUnixTimestamp();
		TSet<FString> UsedMailIds;
		TArray<FTrainProfileMail> CleanedMails;
		for (FTrainProfileMail& Mail : InOut.Mailbox)
		{
			if (Mail.MailId.IsEmpty() || !Mail.MailId.StartsWith(TEXT("Mail-")) || UsedMailIds.Contains(Mail.MailId))
			{
				const FString OldId = Mail.MailId;
				Mail.MailId = MakeUniqueId(TEXT("Mail"), UsedMailIds);
				Warn(FString::Printf(TEXT("mailbox 邮件 mailId 非法或重复（%s），已重新生成"), *OldId));
			}
			UsedMailIds.Add(Mail.MailId);
			TArray<FTrainProfileItem> Attachments;
			for (FTrainProfileItem& Att : Mail.Attachments)
			{
				if (ValidateItem(Att, TEXT("mailbox")))
				{
					Attachments.Add(Att);
				}
				else
				{
					Warn(FString::Printf(TEXT("mailbox 邮件 %s 含非法附件，已移除"), *Mail.MailId));
				}
			}
			Mail.Attachments = MoveTemp(Attachments);
			if (Mail.ExpiresAt > 0 && Mail.ExpiresAt <= NowUnix)
			{
				Warn(FString::Printf(TEXT("mailbox 邮件 %s 已过期，已移除"), *Mail.MailId));
				UE_LOG(LogTemp, Log, TEXT("[TrainGrowth] 邮件过期：%s 已移除"), *Mail.MailId);
				continue;
			}
			if (Mail.CreatedAt < 0) { Mail.CreatedAt = 0; }
			if (Mail.ExpiresAt < 0) { Mail.ExpiresAt = 0; }
			CleanedMails.Add(MoveTemp(Mail));
		}
		if (CleanedMails.Num() > MailboxCapacity)
		{
			Warn(FString::Printf(TEXT("mailbox 超过容量 %d 封，已按顺序保留前 %d 封"), MailboxCapacity, MailboxCapacity));
			CleanedMails.SetNum(MailboxCapacity);
		}
		InOut.Mailbox = MoveTemp(CleanedMails);
	}

	// ---- S5 v3: runes ----
	InOut.Runes.SetNum(TrainRuneSlotCount);
	{
		TSet<FString> SeenRunes;
		for (int32 i = 0; i < TrainRuneSlotCount; ++i)
		{
			FString& RuneId = InOut.Runes[i];
			if (RuneId.IsEmpty())
			{
				continue;
			}
			if (bDataOk && !GameData->FindRune(FName(*RuneId)))
			{
				Warn(FString::Printf(TEXT("runes 槽位 %d 铭文 %s 不存在，已置空"), i + 1, *RuneId));
				RuneId.Reset();
				continue;
			}
			if (SeenRunes.Contains(RuneId))
			{
				Warn(FString::Printf(TEXT("runes 槽位 %d 铭文 %s 重复，已置空"), i + 1, *RuneId));
				RuneId.Reset();
				continue;
			}
			SeenRunes.Add(RuneId);
		}
	}

	// ---- S5 v3: initial rune grant (InitRunes:S5) ----
	{
		const FString InitMarker = TEXT("InitRunes:S5");
		if (!InOut.ProcessedRewardIds.Contains(InitMarker))
		{
			bool bAllPlaced = true;
			for (const TCHAR* InitRune : { TEXT("Rune_Attack"), TEXT("Rune_Guard"), TEXT("Rune_Insight") })
			{
				if (bDataOk && !GameData->FindRune(FName(InitRune)))
				{
					continue;
				}
				bool bExists = InOut.Runes.Contains(InitRune);
				if (!bExists)
				{
					for (const FTrainProfileItem& BagItem : InOut.Bag)
					{
						if (BagItem.IsKind(TEXT("Rune")) && BagItem.DefinitionId.Equals(InitRune))
						{
							bExists = true;
							break;
						}
					}
				}
				if (bExists)
				{
					continue;
				}
				int32 EmptySlot = INDEX_NONE;
				for (int32 i = 0; i < TrainRuneSlotCount; ++i)
				{
					if (InOut.Runes[i].IsEmpty())
					{
						EmptySlot = i;
						break;
					}
				}
				if (EmptySlot != INDEX_NONE)
				{
					InOut.Runes[EmptySlot] = InitRune;
					Warn(FString::Printf(TEXT("初始铭文补发：%s 已放入铭文槽 %d"), InitRune, EmptySlot + 1));
				}
				else if (InOut.Bag.Num() < MaxBagEntries)
				{
					FTrainProfileItem NewRune;
					NewRune.Kind = TEXT("Rune");
					NewRune.InstanceId = MakeUniqueId(TEXT("Rune"), UsedInstanceIds);
					UsedInstanceIds.Add(NewRune.InstanceId);
					NewRune.DefinitionId = InitRune;
					InOut.Bag.Add(NewRune);
					Warn(FString::Printf(TEXT("初始铭文补发：%s 已放入背包"), InitRune));
				}
				else
				{
					bAllPlaced = false;
					Warn(FString::Printf(TEXT("初始铭文补发：%s 无空槽且背包已满，已跳过（下次加载重试）"), InitRune));
				}
			}
			if (bAllPlaced)
			{
				InOut.ProcessedRewardIds.Add(InitMarker);
			}
		}
	}

	if (InOut.DungeonKeys < 0)
	{
		InOut.DungeonKeys = 5;
		Warn(TEXT("dungeonKeys 小于 0，已用默认值 5"));
	}

	// ---- S5 v3: glory recompute from equipped 5 slots ----
	{
		int32 Sum = 0;
		for (int32 i = 0; i < TrainEquipmentSlotCount; ++i)
		{
			if (InOut.Equipment.IsValidIndex(i) && !InOut.Equipment[i].IsEmpty())
			{
				Sum += FMath::Max(0, InOut.Equipment[i].GloryLevel);
			}
		}
		const int32 NewCurrent = (Sum + TrainEquipmentSlotCount - 1) / TrainEquipmentSlotCount;
		if (InOut.Glory.Current != NewCurrent)
		{
			Warn(FString::Printf(TEXT("glory.current %d 与已穿戴装备重算值 %d 不一致，已修正为 %d"), InOut.Glory.Current, NewCurrent, NewCurrent));
			InOut.Glory.Current = NewCurrent;
		}
		if (InOut.Glory.Highest < InOut.Glory.Current)
		{
			Warn(FString::Printf(TEXT("glory.highest %d 小于 current %d，已修正为 current"), InOut.Glory.Highest, InOut.Glory.Current));
			InOut.Glory.Highest = InOut.Glory.Current;
		}
	}

	if (InOut.Currencies.Gold < 0)
	{
		InOut.Currencies.Gold = 0;
		Warn(TEXT("currencies.gold 小于 0，已用默认值 0"));
	}
	if (InOut.Currencies.Essence < 0)
	{
		InOut.Currencies.Essence = 0;
		Warn(TEXT("currencies.essence 小于 0，已用默认值 0"));
	}

	{
		TArray<FString> BadKeys;
		for (const auto& Pair : InOut.Materials)
		{
			if (Pair.Value < 0)
			{
				BadKeys.Add(Pair.Key);
			}
		}
		for (const FString& K : BadKeys)
		{
			InOut.Materials.Remove(K);
			Warn(FString::Printf(TEXT("materials.%s 小于 0，已移除"), *K));
		}
	}

	if (!FMath::IsFinite(InOut.Settings.MouseSensitivity) ||
		InOut.Settings.MouseSensitivity < MinMouseSensitivity ||
		InOut.Settings.MouseSensitivity > MaxMouseSensitivity)
	{
		InOut.Settings.MouseSensitivity = 1.0f;
		Warn(TEXT("settings.mouseSensitivity 超出 0.2–3.0，已用默认值 1.0"));
	}

	// ---- S3 v2: worldProgress / party ----
	if (InOut.WorldProgress.DummyKills < 0)
	{
		InOut.WorldProgress.DummyKills = 0;
		Warn(TEXT("worldProgress.dummyKills 小于 0，已用默认值 0"));
	}
	if (InOut.WorldProgress.TotalDamage < 0)
	{
		InOut.WorldProgress.TotalDamage = 0;
		Warn(TEXT("worldProgress.totalDamage 小于 0，已用默认值 0"));
	}
	{
		// 等级由击杀数推导（每 5 击杀 +1 级，1–99 级）；不一致时以击杀数为准修正。
		const int32 ExpectedLevel = TrainWorldProgressLevelForKills(InOut.WorldProgress.DummyKills);
		if (InOut.WorldProgress.Level != ExpectedLevel)
		{
			Warn(FString::Printf(TEXT("worldProgress.level %d 与击杀数推导值 %d 不一致，已修正为 %d"),
				InOut.WorldProgress.Level, ExpectedLevel, ExpectedLevel));
			InOut.WorldProgress.Level = ExpectedLevel;
		}
	}

	if (InOut.Party.PreferredRoleId.IsEmpty())
	{
		InOut.Party.PreferredRoleId = TEXT("Assault");
		Warn(TEXT("party.preferredRoleId 为空，已用默认值 Assault"));
	}
	else if (GameData && GameData->IsDataValid() && GameData->FindTable(TEXT("Roles")))
	{
		if (!GameData->FindRole(FName(*InOut.Party.PreferredRoleId)))
		{
			Warn(FString::Printf(TEXT("party.preferredRoleId %s 不存在于 Roles 表，已用默认值 Assault"), *InOut.Party.PreferredRoleId));
			InOut.Party.PreferredRoleId = TEXT("Assault");
		}
	}
}

bool UTrainProfileSubsystem::Save(FString& OutError)
{
	OutError.Reset();
	if (!bHasProfile || !IsValidProfileId(Data.ProfileId))
	{
		OutError = TEXT("存档失败：未选择有效档案");
		LastError = OutError;
		return false;
	}

	Data.SchemaVersion = CurrentSchemaVersion;
	FString Json;
	if (!SerializeProfile(Data, Json) || Json.IsEmpty())
	{
		OutError = TEXT("存档失败：无法序列化档案");
		LastError = OutError;
		return false;
	}

	const FString MainPath = GetProfileFilePath(Data.ProfileId);
	const FString BakPath = GetProfileFilePath(Data.ProfileId, TEXT("bak"));
	const FString TmpPath = GetProfileFilePath(Data.ProfileId, TEXT("tmp"));
	IFileManager& FM = IFileManager::Get();

	IFileManager::Get().MakeDirectory(*GetProfilesDirectory(), true);

	if (!FFileHelper::SaveStringToFile(Json, *TmpPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		OutError = TEXT("存档失败：无法写入临时文件");
		LastError = OutError;
		FM.Delete(*TmpPath, false, true, true);
		UE_LOG(LogTemp, Error, TEXT("[TrainProfile] %s"), *OutError);
		return false;
	}

	const bool bMainExists = FM.FileExists(*MainPath);
	if (bMainExists)
	{
		if (!FM.Move(*BakPath, *MainPath, true, true))
		{
			OutError = TEXT("存档失败：无法写入备份文件");
			LastError = OutError;
			FM.Delete(*TmpPath, false, true, true);
			UE_LOG(LogTemp, Error, TEXT("[TrainProfile] %s"), *OutError);
			return false;
		}
	}

	if (!FM.Move(*MainPath, *TmpPath, true, true))
	{
		if (bMainExists)
		{
			FM.Move(*MainPath, *BakPath, true, true);
		}
		FM.Delete(*TmpPath, false, true, true);
		OutError = TEXT("存档失败：无法写入主存档文件");
		LastError = OutError;
		UE_LOG(LogTemp, Error, TEXT("[TrainProfile] %s"), *OutError);
		return false;
	}

	PersistenceMessage = FString::Printf(TEXT("已保存到档案 %s"), *Data.ProfileId);
	StatusMessage = PersistenceMessage;
	LastError.Reset();
	++Revision;
	UE_LOG(LogTemp, Display, TEXT("[TrainProfile] %s"), *PersistenceMessage);
	return true;
}

bool UTrainProfileSubsystem::Save()
{
	FString Err;
	return Save(Err);
}

bool UTrainProfileSubsystem::LoadProfileById(const FString& InId, FTrainProfileData& OutData, FString& OutError) const
{
	OutError.Reset();
	if (!IsValidProfileId(InId))
	{
		OutError = TEXT("档案名非法");
		return false;
	}
	const FString MainPath = GetProfileFilePath(InId);
	const FString BakPath = GetProfileFilePath(InId, TEXT("bak"));
	const FString Path = IFileManager::Get().FileExists(*MainPath) ? MainPath : (IFileManager::Get().FileExists(*BakPath) ? BakPath : FString());
	if (Path.IsEmpty())
	{
		OutError = FString::Printf(TEXT("档案不存在：%s"), *InId);
		return false;
	}
	FTrainProfileData Loaded;
	int32 Version = 0;
	TArray<FString> Warnings;
	FString Err;
	bool bTooNew = false;
	if (!LoadFileAsProfile(Path, InId, Loaded, Version, Warnings, Err, bTooNew))
	{
		OutError = Err;
		return false;
	}
	Loaded.SchemaVersion = CurrentSchemaVersion;
	OutData = Loaded;
	return true;
}

bool UTrainProfileSubsystem::SaveProfileById(const FString& InId, const FTrainProfileData& InData, FString& OutError) const
{
	OutError.Reset();
	if (!IsValidProfileId(InId))
	{
		OutError = TEXT("存档失败：档案名非法");
		return false;
	}
	FTrainProfileData Copy = InData;
	Copy.ProfileId = InId;
	Copy.SchemaVersion = CurrentSchemaVersion;
	FString Json;
	if (!SerializeProfile(Copy, Json) || Json.IsEmpty())
	{
		OutError = TEXT("存档失败：无法序列化档案");
		return false;
	}
	const FString MainPath = GetProfileFilePath(InId);
	const FString BakPath = GetProfileFilePath(InId, TEXT("bak"));
	const FString TmpPath = GetProfileFilePath(InId, TEXT("tmp"));
	IFileManager& FM = IFileManager::Get();
	FM.MakeDirectory(*GetProfilesDirectory(), true);
	if (!FFileHelper::SaveStringToFile(Json, *TmpPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		OutError = TEXT("存档失败：无法写入临时文件");
		FM.Delete(*TmpPath, false, true, true);
		return false;
	}
	const bool bMainExists = FM.FileExists(*MainPath);
	if (bMainExists)
	{
		if (!FM.Move(*BakPath, *MainPath, true, true))
		{
			OutError = TEXT("存档失败：无法写入备份文件");
			FM.Delete(*TmpPath, false, true, true);
			return false;
		}
	}
	if (!FM.Move(*MainPath, *TmpPath, true, true))
	{
		if (bMainExists)
		{
			FM.Move(*MainPath, *BakPath, true, true);
		}
		FM.Delete(*TmpPath, false, true, true);
		OutError = TEXT("存档失败：无法写入主存档文件");
		return false;
	}
	return true;
}

bool UTrainProfileSubsystem::ReloadCurrentFromDisk(FString& OutError)
{
	OutError.Reset();
	if (!bHasProfile || !IsValidProfileId(Data.ProfileId))
	{
		OutError = TEXT("同步失败：未选择有效档案");
		return false;
	}
	const bool bLoaded = LoadProfileFromDisk(Data.ProfileId, OutError);
	if (bLoaded)
	{
		++Revision;
	}
	return bLoaded;
}

bool UTrainProfileSubsystem::SetQualityTier(ETrainQualityTier Tier, FString& OutError)
{
	OutError.Reset();
	if (!bHasProfile)
	{
		OutError = TEXT("存档失败：未选择有效档案");
		return false;
	}
	Data.Settings.QualityTier = Tier;
	FString Summary;
	TrainQuality::Apply(Tier, Summary);
	return Save(OutError);
}

bool UTrainProfileSubsystem::SetMouseSensitivity(float Sensitivity, FString& OutError)
{
	OutError.Reset();
	if (!bHasProfile)
	{
		OutError = TEXT("存档失败：未选择有效档案");
		return false;
	}
	if (!FMath::IsFinite(Sensitivity) || Sensitivity < MinMouseSensitivity || Sensitivity > MaxMouseSensitivity)
	{
		OutError = TEXT("鼠标灵敏度需在 0.2–3.0 之间");
		return false;
	}
	Data.Settings.MouseSensitivity = Sensitivity;
	return Save(OutError);
}

void UTrainProfileSubsystem::DeleteTestProfile(const FString& InId)
{
	if (!InId.StartsWith(TEXT("Test_")) || !IsValidProfileId(InId))
	{
		return;
	}
	IFileManager& FM = IFileManager::Get();
	FM.Delete(*GetProfileFilePath(InId), false, true, true);
	FM.Delete(*GetProfileFilePath(InId, TEXT("bak")), false, true, true);
	FM.Delete(*GetProfileFilePath(InId, TEXT("tmp")), false, true, true);
	TArray<FString> CorruptFiles;
	FM.FindFiles(CorruptFiles, *(GetProfilesDirectory() / (InId + TEXT(".json.corrupt.*"))), true, false);
	for (const FString& F : CorruptFiles)
	{
		FM.Delete(*(GetProfilesDirectory() / F), false, true, true);
	}
	if (Data.ProfileId == InId)
	{
		bHasProfile = false;
		Data = FTrainProfileData();
	}
}

bool UTrainProfileSubsystem::LoadProfileFromDisk(const FString& InId, FString& OutError)
{
	OutError.Reset();
	const FString MainPath = GetProfileFilePath(InId);
	const FString BakPath = GetProfileFilePath(InId, TEXT("bak"));
	const FString TmpPath = GetProfileFilePath(InId, TEXT("tmp"));
	IFileManager& FM = IFileManager::Get();

	// Stale temp files must never affect the main file.
	if (FM.FileExists(*TmpPath))
	{
		FM.Delete(*TmpPath, false, true, true);
	}

	const bool bMainExists = FM.FileExists(*MainPath);
	const bool bBakExists = FM.FileExists(*BakPath);

	if (bMainExists)
	{
		FTrainProfileData Loaded;
		int32 Version = 0;
		TArray<FString> Warnings;
		FString Err;
		bool bTooNew = false;
		const bool bOk = LoadFileAsProfile(MainPath, InId, Loaded, Version, Warnings, Err, bTooNew);
		if (bOk)
		{
			LogWarnings(Warnings);
			Data = Loaded;
			bHasProfile = true;
			Data.SchemaVersion = CurrentSchemaVersion;
			if (Version < CurrentSchemaVersion)
			{
				FString SaveErr;
				if (!Save(SaveErr))
				{
					OutError = SaveErr;
					StatusMessage = SaveErr;
					return false;
				}
				PersistenceMessage = FString::Printf(TEXT("已迁移存档并保存到档案 %s"), *InId);
				StatusMessage = PersistenceMessage;
				UE_LOG(LogTemp, Display, TEXT("[TrainProfile] %s"), *PersistenceMessage);
				return true;
			}
			PersistenceMessage = FString::Printf(TEXT("已加载档案 %s"), *InId);
			StatusMessage = PersistenceMessage;
			LastError.Reset();
			return true;
		}

		if (bTooNew)
		{
			OutError = Err;
			StatusMessage = Err;
			LastError = Err;
			UE_LOG(LogTemp, Warning, TEXT("[TrainProfile] %s"), *Err);
			return false;
		}

		// Corrupt main: isolate it first, then try backup.
		UE_LOG(LogTemp, Warning, TEXT("[TrainProfile] 警告：主档 %s 无效（%s），尝试备份恢复"), *InId, *Err);
		const FString CorruptPath = MakeCorruptPath(InId);
		if (!FM.Move(*CorruptPath, *MainPath, true, true))
		{
			OutError = TEXT("存档失败：无法隔离损坏主档");
			StatusMessage = OutError;
			LastError = OutError;
			UE_LOG(LogTemp, Error, TEXT("[TrainProfile] %s"), *OutError);
			return false;
		}

		if (bBakExists)
		{
			FString BakJson;
			FTrainProfileData BakData;
			int32 BakVersion = 0;
			TArray<FString> BakWarnings;
			FString BakErr;
			bool bBakTooNew = false;
			if (LoadFileAsProfile(BakPath, InId, BakData, BakVersion, BakWarnings, BakErr, bBakTooNew))
			{
				LogWarnings(BakWarnings);
				Data = BakData;
				bHasProfile = true;
				Data.SchemaVersion = CurrentSchemaVersion;
				FString SaveErr;
				if (Save(SaveErr))
				{
					PersistenceMessage = TEXT("存档损坏，已恢复备份");
					StatusMessage = PersistenceMessage;
					UE_LOG(LogTemp, Warning, TEXT("[TrainProfile] %s：%s"), *InId, *PersistenceMessage);
					return true;
				}
				OutError = SaveErr;
				StatusMessage = SaveErr;
				return false;
			}
			UE_LOG(LogTemp, Warning, TEXT("[TrainProfile] 警告：备份 %s 也无效（%s），新建默认档案"), *InId, *BakErr);
		}

		ResetToDefaults(InId);
		bHasProfile = true;
		FString SaveErr;
		if (!Save(SaveErr))
		{
			OutError = SaveErr;
			StatusMessage = SaveErr;
			return false;
		}
		PersistenceMessage = TEXT("存档损坏，已新建档案");
		StatusMessage = PersistenceMessage;
		UE_LOG(LogTemp, Warning, TEXT("[TrainProfile] %s：%s"), *InId, *PersistenceMessage);
		return true;
	}

	// Main missing: try backup, else fresh default.
	if (bBakExists)
	{
		FTrainProfileData BakData;
		int32 BakVersion = 0;
		TArray<FString> BakWarnings;
		FString BakErr;
		bool bBakTooNew = false;
		if (LoadFileAsProfile(BakPath, InId, BakData, BakVersion, BakWarnings, BakErr, bBakTooNew))
		{
			LogWarnings(BakWarnings);
			Data = BakData;
			bHasProfile = true;
			Data.SchemaVersion = CurrentSchemaVersion;
			FString SaveErr;
			if (Save(SaveErr))
			{
				PersistenceMessage = TEXT("主档缺失，已从备份恢复");
				StatusMessage = PersistenceMessage;
				UE_LOG(LogTemp, Warning, TEXT("[TrainProfile] %s：%s"), *InId, *PersistenceMessage);
				return true;
			}
			OutError = SaveErr;
			StatusMessage = SaveErr;
			return false;
		}
	}

	ResetToDefaults(InId);
	bHasProfile = true;
	FString SaveErr;
	if (!Save(SaveErr))
	{
		OutError = SaveErr;
		StatusMessage = SaveErr;
		return false;
	}
	StatusMessage = PersistenceMessage;
	return true;
}
